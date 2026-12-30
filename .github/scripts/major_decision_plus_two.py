#!/usr/bin/env python3
"""Approve pending major decisions that meet the "+2" rule in GOVERNANCE.md.

Votes are the reactions on the comment or PR review that called the vote.
Reactions on the issue or PR itself are interest in the feature, not votes.

Reads and writes go through the gh CLI, which takes its token from GH_TOKEN:
    major_decision_plus_two.py --repo valkey-io/valkey --dry-run
"""

import argparse
import json
import re
import subprocess
import sys
from datetime import datetime, timedelta, timezone

PENDING_LABELS = ("major-decision-pending", "major-decision-pending-auto-approve")
APPROVED_LABEL = "major-decision-approved"
DEFERRED_LABEL = "major-decision-deferred"
VOTING_PERIOD = timedelta(days=14)
VOTES_NEEDED = 2
APPROVAL_PREFIX = "Approved via +2 (GOVERNANCE.md): "
GOVERNANCE_FILES = {"GOVERNANCE.md", "MAINTAINERS.md"}

ITEM_FIELDS = """
    __typename
    ... on Issue { %(common)s }
    ... on PullRequest {
      %(common)s
      reviews(last: 100) { nodes { id url body createdAt: submittedAt author { login __typename } } }
      files(first: 100) { nodes { path } }
    }
""" % {"common": """
      number title state
      author { login }
      labels(first: 100) { nodes { name } }
      comments(last: 100) { nodes { id url body createdAt author { login __typename } } }
"""}

SEARCH_QUERY = """
query($q: String!, $cursor: String) {
  search(query: $q, type: ISSUE, first: 25, after: $cursor) {
    pageInfo { hasNextPage endCursor }
    nodes { %s }
  }
}""" % ITEM_FIELDS

ITEM_QUERY = """
query($owner: String!, $name: String!, $number: Int!) {
  repository(owner: $owner, name: $name) { issueOrPullRequest(number: $number) { %s } }
}""" % ITEM_FIELDS

REACTIONS_QUERY = """
query($id: ID!) {
  node(id: $id) {
    ... on Reactable {
      up: reactions(content: THUMBS_UP, first: 100) { pageInfo { hasNextPage } nodes { user { login } } }
      down: reactions(content: THUMBS_DOWN, first: 100) { pageInfo { hasNextPage } nodes { user { login } } }
    }
  }
}"""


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


VOTE_OPTIONS = r":\+1:\s*/\s*:-1:|👍\s*/\s*👎|\+/-\s?1"
VOTE_ASK = re.compile(r"\bvote\b|" + VOTE_OPTIONS, re.I)
# Someone answering ("I vote for FORCE", "my vote would be ...") is not asking.
FIRST_PERSON_VOTE = re.compile(r"\b(?:i|i'd|i'll|my|would)\s+(?:also\s+)?vote\b", re.I)
# A line that opens with "Major decision", after markup or @mentions. Mid-line
# mentions ("Why is this a major decision?") are discussion, not a call.
MAJOR_DECISION_LINE = re.compile(
    r"^[#*_\s]*(?:@[\w/.-]+[\s,:]*)*[#*_\s]*major[\s-]+decision\b(?!-)", re.I | re.M)


def is_vote_call(body):
    """Whether a comment asks the TSC to vote.

    Pinging individuals ("@ranshid can you vote on this?") is a nudge toward an
    earlier call, so an ask needs the core-team ping or the 👍/👎 options.
    """
    text = unquoted(body)
    if MAJOR_DECISION_LINE.search(text):
        return True
    ask = FIRST_PERSON_VOTE.sub("", text)
    if "@valkey-io/core-team" in ask and VOTE_ASK.search(ask):
        return True
    return bool(re.search(r"please vote", ask, re.I) and re.search(VOTE_OPTIONS, ask))


def find_vote_call(item):
    """The latest vote call by a human: a new call supersedes an earlier one."""
    candidates = item["comments"]["nodes"] + (item.get("reviews") or {"nodes": []})["nodes"]
    # A pending review has no submission time.
    calls = [c for c in candidates
             if c["createdAt"] and (c["author"] or {}).get("__typename") != "Bot" and is_vote_call(c["body"])]
    return max(calls, key=lambda c: c["createdAt"]) if calls else None


def is_governance(item, call):
    """Governance decisions need two thirds of the TSC and can't use +2."""
    paths = {f["path"] for f in (item.get("files") or {"nodes": []})["nodes"]}
    text = item["title"] + "\n" + unquoted(call["body"])
    return bool(paths & GOVERNANCE_FILES or re.search(r"\bgovernance\b", text, re.I))


def approval_posted(item, call):
    """Whether this script already posted its approval of this vote call."""
    return any((c["author"] or {}).get("__typename") == "Bot" and c["body"].startswith(APPROVAL_PREFIX)
               and " on %s, " % call["url"] in c["body"] for c in item["comments"]["nodes"])


def evaluate(item, tsc, get_reactions, now):
    """Return (approved, reason, vote call, TSC 👍s, TSC 👎s)."""
    labels = {label["name"] for label in item["labels"]["nodes"]}
    if item["state"] != "OPEN" or not labels & set(PENDING_LABELS):
        return False, "not an open pending decision", None, [], []
    if DEFERRED_LABEL in labels:
        return False, "deferred", None, [], []
    call = find_vote_call(item)
    if not call:
        return False, "no vote comment", None, [], []

    reactions = get_reactions(call["id"])
    up, down = ([t for t in tsc if t.lower() in {login.lower() for login in reactions[key]}]
                for key in ("up", "down"))
    age = now - datetime.strptime(call["createdAt"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
    if is_governance(item, call):
        reason = "governance decision, +2 does not apply"
    # Otherwise anyone could edit an old comment that has two TSC 👍 into a vote call.
    elif ((call["author"] or {}).get("login") or "").lower() not in {t.lower() for t in tsc}:
        reason = "vote not called by the TSC"
    # The approved label goes on before the comment, so someone removed it since.
    elif approval_posted(item, call) and APPROVED_LABEL not in labels:
        reason = "moved back to pending, needs a new vote call"
    elif down:
        reason = "TSC 👎"
    elif len(up) < VOTES_NEEDED:
        reason = "fewer than %d TSC 👍" % VOTES_NEEDED
    elif age < VOTING_PERIOD:
        reason = "vote is %d days old" % age.days
    else:
        return True, "+2", call, up, down
    return False, reason, call, up, down


def gh(*args):
    result = subprocess.run(["gh", "api", *args], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                            universal_newlines=True)
    if result.returncode:
        raise RuntimeError("gh api %s: %s" % (args[0], result.stderr.strip()))
    return json.loads(result.stdout) if result.stdout.strip() else None


def graphql(query, **variables):
    args = ["graphql", "-f", "query=" + query]
    for name, value in variables.items():
        if value is not None:
            args += ["-F" if isinstance(value, int) else "-f", "%s=%s" % (name, value)]
    return gh(*args)["data"]


def fetch_items(repo):
    query = "repo:%s is:open label:%s" % (repo, ",".join(PENDING_LABELS))
    items, cursor = [], None
    while True:
        page = graphql(SEARCH_QUERY, q=query, cursor=cursor)["search"]
        items += page["nodes"]
        if not page["pageInfo"]["hasNextPage"]:
            return items
        cursor = page["pageInfo"]["endCursor"]


def fetch_item(repo, number):
    owner, name = repo.split("/")
    return graphql(ITEM_QUERY, owner=owner, name=name, number=number)["repository"]["issueOrPullRequest"]


def fetch_reactions(comment_id):
    node = graphql(REACTIONS_QUERY, id=comment_id)["node"]
    if node["up"]["pageInfo"]["hasNextPage"] or node["down"]["pageInfo"]["hasNextPage"]:
        raise RuntimeError("more than 100 reactions on %s" % comment_id)
    return {key: [n["user"]["login"] for n in node[key]["nodes"] if n["user"]] for key in ("up", "down")}


def approval_comment(call, up):
    return APPROVAL_PREFIX + "%s 👍 on %s, no 👎." % (", ".join("@" + u for u in up), call["url"])


def approve(repo, item, call, up):
    issue = "repos/%s/issues/%d" % (repo, item["number"])
    gh(issue + "/labels", "-f", "labels[]=" + APPROVED_LABEL)
    # Already there when an earlier run failed after posting it.
    if not approval_posted(item, call):
        gh(issue + "/comments", "-f", "body=" + approval_comment(call, up))
    # Last, so that a failure above is retried on the next run.
    for label in PENDING_LABELS:
        if label in {l["name"] for l in item["labels"]["nodes"]}:
            try:
                gh(issue + "/labels/" + label, "-X", "DELETE")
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
    failed = []
    for item in fetch_items(args.repo):
        number = item["number"]
        try:
            result = evaluate(item, tsc, fetch_reactions, datetime.now(timezone.utc))
            if result[0] and not args.dry_run:
                # Re-read in case the item or its votes changed during this run.
                item = fetch_item(args.repo, number)
                result = evaluate(item, tsc, fetch_reactions, datetime.now(timezone.utc))
            approved, reason, call, up, down = result
            if approved and not args.dry_run:
                approve(args.repo, item, call, up)
            print("#%d %s: %s%s" % (
                number, ("would approve" if args.dry_run else "approved") if approved else "skipped", reason,
                " (👍 %s; 👎 %s; %s)" % (", ".join(up) or "none", ", ".join(down) or "none", call["url"])
                if call else ""))
        except Exception as error:
            failed.append(number)
            print("::error::Failed to process #%d: %s" % (number, error))
    if failed:
        sys.exit("Failed to process: " + ", ".join("#%d" % n for n in failed))


if __name__ == "__main__":
    main()
