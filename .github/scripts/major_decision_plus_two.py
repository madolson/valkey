#!/usr/bin/env python3
"""Post the vote status of pending major decisions, and approve those that meet
the "+2" rule in GOVERNANCE.md.

A comment or PR review with both "major decision" and @valkey-io/core-team calls
the vote, and the reactions on it are the votes. Reactions on the issue or PR
itself are interest in the feature, not votes.

Each item gets one status comment, found by its marker and edited in place.

Reads and writes go through the gh CLI, which takes its token from GH_TOKEN:
    major_decision_plus_two.py --repo valkey-io/valkey --dry-run
"""

import argparse
import json
import re
import subprocess
import sys
import time
from datetime import datetime, timedelta, timezone

AUTO_LABEL = "major-decision-pending-auto-approve"
PENDING_LABELS = ("major-decision-pending", AUTO_LABEL)
APPROVED_LABEL = "major-decision-approved"
DEFERRED_LABEL = "major-decision-deferred"
VOTING_PERIOD = timedelta(days=14)
VOTES_NEEDED = 2
APPROVAL_PREFIX = "Approved via +2 (GOVERNANCE.md): "
GOVERNANCE_FILES = {"GOVERNANCE.md", "MAINTAINERS.md"}
CORE_TEAM = "@valkey-io/core-team"
STATUS_MARKER = "<!-- valkey-major-decision-status -->"
STATUS_PREFIX = STATUS_MARKER + "\n**Major decision status:** "
UPDATED_PREFIX = "\n\nLast updated "
# The cron time of the auto-approve workflow, in UTC.
DAILY_RUN_HOUR = 3
# GitHub allows 80 content-creating requests a minute and 500 an hour.
SECONDS_BETWEEN_WRITES = 5
# GitHub asks for at least a minute, then exponentially longer.
RATE_LIMIT_WAITS = (60, 120, 240, 480)

SEARCH_QUERY = """
query($q: String!, $cursor: String) {
  search(query: $q, type: ISSUE, first: 100, after: $cursor) {
    pageInfo { hasNextPage endCursor }
    nodes { ... on Issue { number } ... on PullRequest { number } }
  }
}"""

ITEM_QUERY = """
query($owner: String!, $name: String!, $number: Int!, $comments: String, $reviews: String) {
  repository(owner: $owner, name: $name) {
    issueOrPullRequest(number: $number) {
      ... on Issue { %(common)s }
      ... on PullRequest {
        %(common)s
        reviews(last: 100, before: $reviews) {
          pageInfo { hasPreviousPage startCursor }
          nodes { id url body createdAt: submittedAt author { login __typename } }
        }
        files(first: 100) { nodes { path } }
      }
    }
  }
}""" % {"common": """
        number title state
        labels(first: 100) { nodes { name } }
        timelineItems(last: 100, itemTypes: LABELED_EVENT) {
          nodes { ... on LabeledEvent { createdAt label { name } } }
        }
        comments(last: 100, before: $comments) {
          pageInfo { hasPreviousPage startCursor }
          nodes { id fullDatabaseId url body createdAt author { login __typename } }
        }
"""}

REACTIONS_QUERY = """
query($id: ID!) {
  node(id: $id) {
    ... on Reactable {
      up: reactions(content: THUMBS_UP, first: 100) { pageInfo { hasNextPage } nodes { user { login } } }
      down: reactions(content: THUMBS_DOWN, first: 100) { pageInfo { hasNextPage } nodes { user { login } } }
    }
  }
}"""


class RateLimited(Exception):
    """GitHub kept refusing requests after every wait."""


def parse_tsc(text):
    """The GitHub IDs in the "Current Maintainers" table of MAINTAINERS.md."""
    tsc, in_section = [], False
    for line in text.splitlines():
        if line.startswith("## "):
            in_section = line.lower().startswith("## current maintainers")
        match = re.search(r"\|\s*@([\w-]+)\s*\|", line)
        if match and in_section:
            tsc.append(match.group(1))
    if not tsc:
        raise RuntimeError("could not parse the TSC from MAINTAINERS.md")
    return tsc


def unquoted(body):
    return "\n".join(line for line in (body or "").splitlines() if not line.lstrip().startswith(">"))


def parse_time(text):
    return datetime.strptime(text, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)


def is_bot(comment):
    return (comment["author"] or {}).get("__typename") == "Bot"


def is_vote_call(body):
    text = unquoted(body).lower()
    return "major decision" in text and CORE_TEAM in text


def find_vote_call(item):
    """The latest vote call by a human: a new call supersedes an earlier one."""
    candidates = item["comments"]["nodes"] + (item.get("reviews") or {"nodes": []})["nodes"]
    # A pending review has no submission time.
    calls = [c for c in candidates if c["createdAt"] and not is_bot(c) and is_vote_call(c["body"])]
    return max(calls, key=lambda c: c["createdAt"]) if calls else None


def is_governance(item, call):
    """Governance decisions need two thirds of the TSC and can't use +2."""
    paths = {f["path"] for f in (item.get("files") or {"nodes": []})["nodes"]}
    text = item["title"] + "\n" + unquoted(call["body"])
    return bool(paths & GOVERNANCE_FILES or re.search(r"\bgovernance\b", text, re.I))


def approval_posted(item, call):
    """Whether this script already posted its approval of this vote call."""
    return any(is_bot(c) and c["body"].startswith(APPROVAL_PREFIX) and " on %s, " % call["url"] in c["body"]
               for c in item["comments"]["nodes"])


def evaluate(item, tsc, get_reactions, now):
    """Return (approved, status, vote call, TSC 👍s, TSC 👎s). The status is None if there is nothing to say."""
    labels = {label["name"] for label in item["labels"]["nodes"]}
    if item["state"] != "OPEN":
        return False, None, None, [], []
    if not labels & set(PENDING_LABELS):
        # Someone else approved it, so the status comment still says it is pending.
        outdated = APPROVED_LABEL in labels and any(
            not c["body"].startswith(STATUS_PREFIX + "Approved") for c in find_status_comments(item)[:1])
        return False, "Approved." if outdated else None, None, [], []
    call = find_vote_call(item)
    deferred = "Deferred, so +2 does not apply."
    if not call and DEFERRED_LABEL in labels:
        return False, deferred, None, [], []
    if not call:
        # The backticks keep this from pinging the team.
        return False, ('No vote comment yet. No comment here contains both "Major decision" and `%s`. '
                       "Posting one starts the vote." % CORE_TEAM), None, [], []

    reactions = get_reactions(call["id"])
    up, down = ([t for t in tsc if t.lower() in {login.lower() for login in reactions[key]}]
                for key in ("up", "down"))
    plus_two_date = parse_time(call["createdAt"]) + VOTING_PERIOD
    majority = len(tsc) // 2 + 1
    if DEFERRED_LABEL in labels:
        status = deferred
    elif is_governance(item, call):
        status = "Governance decision, so +2 does not apply. It needs two thirds of the TSC, %d of %d 👍." % (
            (2 * len(tsc) + 2) // 3, len(tsc))
    # The approved label goes on before the comment, so someone removed it since.
    elif approval_posted(item, call) and APPROVED_LABEL not in labels:
        status = "Moved back to pending after +2 approved it, so it needs a new vote comment."
    elif not down and len(up) >= VOTES_NEEDED and now >= plus_two_date:
        return True, "Approved via +2.", call, up, down
    elif len(up) >= majority:
        status = "Majority reached, %d of %d 👍. A maintainer can apply `%s`." % (len(up), len(tsc), APPROVED_LABEL)
    elif down:
        status = "A 👎 blocks +2, so this needs a simple majority, %d of %d 👍." % (majority, len(tsc))
    elif len(up) < VOTES_NEEDED:
        status = "Needs %d more 👍 for +2." % (VOTES_NEEDED - len(up))
    else:
        status = "+2 possible on %s if nobody on the TSC votes 👎." % plus_two_date.strftime("%Y-%m-%d")
    return False, status, call, up, down


def auto_approve_date(item, now):
    """When the approve job in the workflow will approve this item, or None."""
    if AUTO_LABEL not in {label["name"] for label in item["labels"]["nodes"]}:
        return None
    labeled = [e["createdAt"] for e in item["timelineItems"]["nodes"] if e["label"]["name"] == AUTO_LABEL]
    if not labeled:
        return None
    due = parse_time(max(labeled)) + VOTING_PERIOD
    if due <= now:
        # Today's run missed it. A date here would change every day until a run succeeds.
        return "the next daily run"
    run = due.replace(hour=DAILY_RUN_HOUR, minute=0, second=0, microsecond=0)
    return (run if run >= due else run + timedelta(days=1)).strftime("%Y-%m-%d")


def status_comment(item, tsc, result, now):
    approved, status, call, up, down = result
    text = STATUS_PREFIX + status
    auto_date = auto_approve_date(item, now)
    if auto_date and not approved:
        text += "\n\nThe `%s` label approves this on %s." % (AUTO_LABEL, auto_date)
    if call:
        text += "\n\nVote comment: %s\n👍 %s\n👎 %s\nNot voted: %s" % (
            call["url"], *(", ".join(names) or "none"
                           for names in (up, down, [t for t in tsc if t not in up + down])))
    return text + UPDATED_PREFIX + now.strftime("%Y-%m-%d %H:%M UTC. Checked daily, edited when the status changes.")


def find_status_comments(item):
    """This script's status comments, oldest first."""
    return sorted((c for c in item["comments"]["nodes"] if is_bot(c) and c["body"].startswith(STATUS_MARKER)),
                  key=lambda c: c["createdAt"])


def status_action(item, body):
    """Return ("post", None), ("edit", comment) or ("unchanged", comment)."""
    existing = find_status_comments(item)
    if not existing:
        return "post", None
    # Every edit moves the item to the top of "recently updated", so the time alone isn't worth one.
    same = existing[0]["body"].rpartition(UPDATED_PREFIX)[0] == body.rpartition(UPDATED_PREFIX)[0]
    return "unchanged" if same else "edit", existing[0]


def gh(*args):
    for wait in RATE_LIMIT_WAITS + (None,):
        result = subprocess.run(["gh", "api", *args], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                universal_newlines=True)
        if not result.returncode:
            return json.loads(result.stdout) if result.stdout.strip() else None
        error = "gh api %s: %s" % (args[0], result.stderr.strip())
        # Nothing else is retried here: a comment may exist despite a 502.
        if not re.search(r"secondary rate limit|HTTP 429", error, re.I):
            raise RuntimeError(error)
        if wait is None:
            raise RateLimited(error)
        print("Rate limited, waiting %d seconds" % wait, flush=True)
        time.sleep(wait)


def write(*args):
    gh(*args)
    time.sleep(SECONDS_BETWEEN_WRITES)


def graphql(query, **variables):
    args = ["graphql", "-f", "query=" + query]
    for name, value in variables.items():
        if value is not None:
            args += ["-F" if isinstance(value, int) else "-f", "%s=%s" % (name, value)]
    return gh(*args)["data"]


def fetch_numbers(repo):
    # Approved items too, to finish the status comment of one approved outside this script.
    query = "repo:%s is:open label:%s" % (repo, ",".join(PENDING_LABELS + (APPROVED_LABEL,)))
    numbers, cursor = [], None
    while True:
        page = graphql(SEARCH_QUERY, q=query, cursor=cursor)["search"]
        numbers += [node["number"] for node in page["nodes"]]
        if not page["pageInfo"]["hasNextPage"]:
            return numbers
        cursor = page["pageInfo"]["endCursor"]


def fetch_item(repo, number):
    """The item with all its comments and reviews, since the status comment can be older than the last 100."""
    owner, name = repo.split("/")
    item, cursors = None, {"comments": None, "reviews": None}
    while cursors:
        page = graphql(ITEM_QUERY, owner=owner, name=name, number=number, **cursors)["repository"]["issueOrPullRequest"]
        item = item or dict(page, comments={"nodes": []}, reviews={"nodes": []})
        for key in list(cursors):
            connection = page.get(key) or {"nodes": [], "pageInfo": {"hasPreviousPage": False}}
            item[key]["nodes"] += connection["nodes"]
            if connection["pageInfo"]["hasPreviousPage"]:
                cursors[key] = connection["pageInfo"]["startCursor"]
            else:
                del cursors[key]
    return item


def fetch_reactions(comment_id):
    node = graphql(REACTIONS_QUERY, id=comment_id)["node"]
    if node["up"]["pageInfo"]["hasNextPage"] or node["down"]["pageInfo"]["hasNextPage"]:
        raise RuntimeError("more than 100 reactions on %s" % comment_id)
    return {key: [n["user"]["login"] for n in node[key]["nodes"] if n["user"]] for key in ("up", "down")}


def approval_comment(call, up):
    return APPROVAL_PREFIX + "%s 👍 on %s, no 👎." % (", ".join("@" + u for u in up), call["url"])


def update_status(repo, item, body):
    action, comment = status_action(item, body)
    if action == "post":
        write("repos/%s/issues/%d/comments" % (repo, item["number"]), "-f", "body=" + body)
    elif action == "edit":
        write("repos/%s/issues/comments/%s" % (repo, comment["fullDatabaseId"]), "-X", "PATCH", "-f", "body=" + body)


def approve(repo, item, call, up, body):
    issue = "repos/%s/issues/%d" % (repo, item["number"])
    write(issue + "/labels", "-f", "labels[]=" + APPROVED_LABEL)
    # Already there when an earlier run failed after posting it.
    if not approval_posted(item, call):
        write(issue + "/comments", "-f", "body=" + approval_comment(call, up))
    update_status(repo, item, body)
    # Last, so that a failure above is retried on the next run.
    for label in PENDING_LABELS:
        if label in {l["name"] for l in item["labels"]["nodes"]}:
            try:
                write(issue + "/labels/" + label, "-X", "DELETE")
            except RuntimeError as error:
                if "HTTP 404" not in str(error):
                    raise


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", required=True)
    parser.add_argument("--maintainers", default="MAINTAINERS.md")
    parser.add_argument("--dry-run", action="store_true", help="log decisions without writing anything")
    args = parser.parse_args()

    with open(args.maintainers, encoding="utf-8") as f:
        tsc = parse_tsc(f.read())
    numbers = fetch_numbers(args.repo)
    counts = {"post": 0, "edit": 0, "unchanged": 0, "approve": 0}
    failed = []
    for number in numbers:
        try:
            # Read here, not in the search, so each write acts on the item as it is now.
            item = fetch_item(args.repo, number)
            now = datetime.now(timezone.utc)
            result = evaluate(item, tsc, fetch_reactions, now)
            approved, status, call, up, _ = result
            if not status:
                continue
            for extra in find_status_comments(item)[1:]:
                print("::warning::#%d has a duplicate status comment: %s" % (number, extra["url"]))
            body = status_comment(item, tsc, result, now)
            action = status_action(item, body)[0]
            if args.dry_run:
                print("#%d would %s:\n%s\n" % (number, "approve and " + action if approved else action, body))
            elif approved:
                approve(args.repo, item, call, up, body)
            else:
                update_status(args.repo, item, body)
            counts[action] += 1
            counts["approve"] += approved
            if not args.dry_run:
                print("#%d %s: %s" % (number, action, status), flush=True)
        except RateLimited as error:
            # Asking again for every other item would extend the limit. Tomorrow's run picks up the rest.
            print("::error::Stopped at #%d: %s" % (number, error))
            failed.append(number)
            break
        except Exception as error:
            failed.append(number)
            print("::error::Failed to process #%d: %s" % (number, error))
    print("%sstatus comments: %d new, %d edited, %d unchanged. Approvals: %d." % (
        "Dry run, nothing written. " if args.dry_run else "",
        counts["post"], counts["edit"], counts["unchanged"], counts["approve"]))
    if failed:
        sys.exit("Failed to process: " + ", ".join("#%d" % n for n in failed))


if __name__ == "__main__":
    main()
