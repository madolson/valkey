#!/usr/bin/env python3
"""Offline tests: python3 .github/scripts/test_major_decision_plus_two.py"""

import subprocess
import sys
import unittest
from datetime import datetime, timedelta, timezone
from unittest import mock

import major_decision_plus_two as plus_two

MAINTAINERS = """## Current Maintainers

| Maintainer    | GitHub ID | Affiliation |
| ------------- | --------- | ----------- |
| Harkrishn     | @hpatro   | Apple       |
| Madelyn Olson | @madolson | Amazon      |

## Current Committers

| Committer     | GitHub ID | Affiliation |
| ------------- | --------- | ----------- |
| Jim Brunner   | @JimB123  | Amazon      |
"""

TSC = ["enjoy-binbin", "hpatro", "madolson", "pingxie", "zuiderkwast"]
CALLED = "2026-12-01T12:00:00Z"
DAY_14 = datetime(2026, 12, 15, 12, tzinfo=timezone.utc)
CALL = "## MAJOR DECISION: Please :+1:/:-1:\n\n@valkey-io/core-team Adds a config."
URL = "https://github.com/valkey-io/valkey/issues/1#issuecomment-1"

# https://github.com/valkey-io/valkey/pull/5201#issuecomment-6916471393
CALL_5201 = ("@valkey-io/core-team For the major decision of adding the config `cluster-voter yes|no|auto` "
             "with `auto` being the default and legacy behavior, TSC members vote 👍 / 👎.")


def comment(body=CALL, created=CALLED, login="madolson", typename="User", cid="c1"):
    return {"id": cid, "fullDatabaseId": "1", "url": URL, "body": body, "createdAt": created,
            "author": {"login": login, "__typename": typename}}


def make_item(*comments, labels=("major-decision-pending",), **fields):
    item = {"number": 1, "title": "Add a config", "state": "OPEN", "author": {"login": "someone"},
            "labels": {"nodes": [{"name": name} for name in labels]},
            "timelineItems": {"nodes": []}, "comments": {"nodes": list(comments)}}
    item.update(fields)
    return item


def evaluate(item, up=(), down=(), now=DAY_14, reactions=None):
    reactions = reactions or {"c1": {"up": up, "down": down}}
    return plus_two.evaluate(item, TSC, reactions.__getitem__, now)


class EvaluateTest(unittest.TestCase):
    def assertSkipped(self, result, reason):
        self.assertFalse(result[0])
        self.assertIn(reason, str(result[1]))

    def test_two_upvotes_pass(self):
        result = evaluate(make_item(comment()), up=["zuiderkwast", "enjoy-binbin", "bbarani"])
        self.assertTrue(result[0])
        self.assertEqual(result[3], ["enjoy-binbin", "zuiderkwast"])

    def test_5201_is_blocked_by_a_tsc_downvote(self):
        self.assertSkipped(evaluate(make_item(comment(CALL_5201, "2026-11-16T12:30:41Z", "zuiderkwast")),
                                    up=["zuiderkwast", "hpatro"], down=["madolson"]), "A 👎 blocks +2")

    def test_downvote_after_the_call_blocks(self):
        item = make_item(comment())
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])
        self.assertSkipped(evaluate(item, up=["madolson", "hpatro"], down=["PingXie"]), "A 👎 blocks +2")

    def test_only_tsc_reactions_count(self):
        self.assertSkipped(evaluate(make_item(comment()), up=["madolson", "bbarani"]), "Needs 1 more")
        self.assertTrue(evaluate(make_item(comment()), up=["madolson", "PingXie"], down=["bbarani"])[0])

    def test_tsc_author_counts_only_with_a_reaction(self):
        item = make_item(comment(), author={"login": "hpatro"})
        self.assertSkipped(evaluate(item, up=["madolson"]), "Needs 1 more")
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])

    def test_voting_period(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(comment()), now=DAY_14 - timedelta(days=1), **votes), "+2 possible on 2026-12-15")
        self.assertSkipped(evaluate(make_item(comment()), now=DAY_14 - timedelta(seconds=1), **votes), "+2 possible on 2026-12-15")
        self.assertTrue(evaluate(make_item(comment()), now=DAY_14, **votes)[0])

    def test_no_vote_comment(self):
        self.assertSkipped(evaluate(make_item(comment("LGTM")), up=["madolson", "hpatro"]), "No vote comment yet")

    def test_quoted_call_is_not_a_call(self):
        self.assertSkipped(evaluate(make_item(comment("> " + CALL_5201 + "\n\nI'm not for it.")),
                                    up=["madolson", "hpatro"]), "No vote comment yet")

    def test_bot_call_is_not_a_call(self):
        self.assertSkipped(evaluate(make_item(comment(typename="Bot")), up=["madolson", "hpatro"]), "No vote comment yet")

    def test_anyone_can_call_the_vote(self):
        self.assertTrue(evaluate(make_item(comment(login="bbarani")), up=["madolson", "hpatro"])[0])

    def test_majority(self):
        up = ["madolson", "hpatro", "PingXie"]
        self.assertSkipped(evaluate(make_item(comment()), up=up, down=["zuiderkwast"]), "Majority reached, 3 of 5")
        self.assertSkipped(evaluate(make_item(comment()), up=up, now=DAY_14 - timedelta(days=1)), "Majority reached")
        self.assertTrue(evaluate(make_item(comment()), up=up)[0])

    def test_moved_back_to_pending_needs_a_new_call(self):
        call = comment()
        posted = comment(plus_two.approval_comment(call, ["hpatro", "madolson"]), login="valkeyrie", typename="Bot")
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(call, posted), **votes), "needs a new vote comment")
        # The same text from a person doesn't count.
        self.assertTrue(evaluate(make_item(call, comment(posted["body"])), **votes)[0])

    def test_latest_call_wins(self):
        item = make_item(comment(cid="old"), comment(created="2026-12-10T12:00:00Z", cid="new"))
        votes = {"up": ["madolson", "hpatro"], "down": []}
        self.assertSkipped(evaluate(item, reactions={"old": votes, "new": votes}), "+2 possible on 2026-12-24")

    def test_review_call(self):
        item = make_item(reviews={"nodes": [comment(created=None, cid="pending"), comment()]}, files={"nodes": []})
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])

    def test_labels_and_state(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertTrue(evaluate(make_item(comment(), labels=["major-decision-pending-auto-approve"]), **votes)[0])
        self.assertSkipped(evaluate(make_item(comment(), labels=[
            "major-decision-pending", "major-decision-deferred"]), **votes), "Deferred")
        self.assertSkipped(evaluate(make_item(comment(), labels=[]), **votes), "None")
        self.assertSkipped(evaluate(make_item(comment(), state="CLOSED"), **votes), "None")
        # Pending was removed without an approval, so its status comment isn't "Approved."
        status = comment(plus_two.STATUS_PREFIX + "Needs 2 more 👍 for +2.", typename="Bot")
        self.assertSkipped(evaluate(make_item(status, labels=[]), **votes), "None")

    def test_governance_decisions_cannot_use_plus_two(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(comment(), title="Amend governance"), **votes), "Governance")
        self.assertSkipped(evaluate(make_item(comment(), files={"nodes": [{"path": "GOVERNANCE.md"}]}), **votes),
                           "Governance")


class VoteCallTest(unittest.TestCase):
    def test_calls(self):
        for body in (CALL, CALL_5201,
                     "@Valkey-io/Core-Team mAjOr DeCiSiOn (👍 / 👎).",
                     "Is this a major decision?\r\n\r\nPing @valkey-io/core-team",
                     "> Should we?\n\n@valkey-io/core-team Major decision"):
            self.assertTrue(plus_two.is_vote_call(body), body)

    def test_not_calls(self):
        for body in (None, "",
                     "## MAJOR DECISION: Please :+1:/:-1:\n\nAdds a config.",
                     "@valkey-io/core-team Please vote 👍 / 👎",
                     "I will flag it as \"major-decision\" and ask @valkey-io/core-team to +/-1.",
                     "> @valkey-io/core-team Major decision\n\nAgreed.",
                     "> Major decision\n\n@valkey-io/core-team ping"):
            self.assertFalse(plus_two.is_vote_call(body), body)


def status_text(item, up=(), down=(), now=DAY_14):
    return plus_two.status_comment(item, TSC, evaluate(item, up, down, now), now)


def labeled(created, name="major-decision-pending-auto-approve"):
    return {"createdAt": created, "label": {"name": name}}


class StatusTest(unittest.TestCase):
    HEAD = "<!-- valkey-major-decision-status -->\n**Major decision status:** "
    TAIL = "\n\nLast updated 2026-12-15 12:00 UTC. Checked daily, edited when the status changes."

    def test_no_vote_comment(self):
        text = status_text(make_item())
        self.assertEqual(text, self.HEAD + 'No vote comment yet. No comment here contains both "Major decision" and '
                         "`@valkey-io/core-team`. Posting one starts the vote." + self.TAIL)

    def test_full_text(self):
        self.assertEqual(
            status_text(make_item(comment()), up=["madolson", "hpatro"], down=["pingxie"]),
            self.HEAD + "A 👎 blocks +2, so this needs a simple majority, 3 of 5 👍."
            "\n\nVote comment: " + URL + "\n👍 hpatro, madolson\n👎 pingxie\nNot voted: enjoy-binbin, zuiderkwast"
            + self.TAIL)

    def test_states(self):
        two, day_13 = ["madolson", "hpatro"], DAY_14 - timedelta(days=1)
        posted = comment(plus_two.approval_comment(comment(), two), typename="Bot")
        for status, text in (
                ("Approved via +2.", status_text(make_item(comment()), two)),
                ("+2 possible on 2026-12-15 if nobody on the TSC votes 👎.",
                 status_text(make_item(comment()), two, now=day_13)),
                ("Needs 2 more 👍 for +2.", status_text(make_item(comment()))),
                ("Needs 1 more 👍 for +2.", status_text(make_item(comment()), two[:1])),
                ("Majority reached, 3 of 5 👍. A maintainer can apply `major-decision-approved`.",
                 status_text(make_item(comment()), two + ["pingxie"], ["zuiderkwast"])),
                ("Governance decision, so +2 does not apply. It needs two thirds of the TSC, 4 of 5 👍.",
                 status_text(make_item(comment(), title="Amend governance"), two)),
                ("Moved back to pending after +2 approved it, so it needs a new vote comment.",
                 status_text(make_item(comment(), posted), two)),
                ("Deferred, so +2 does not apply.",
                 status_text(make_item(labels=["major-decision-pending", "major-decision-deferred"])))):
            self.assertTrue(text.startswith(self.HEAD + status + "\n"), text)

    def test_nobody_is_pinged(self):
        for text in (status_text(make_item()), status_text(make_item(comment()), ["madolson"], ["hpatro"])):
            self.assertNotIn("@", text.replace("`@valkey-io/core-team`", ""))

    def test_auto_approve_date(self):
        for events, date in (
                # The daily run is at 03:00, so a label from later in the day waits for the next one.
                ([labeled("2026-12-10T02:59:00Z")], "2026-12-24"),
                ([labeled("2026-12-10T03:01:00Z")], "2026-12-25"),
                ([labeled("2026-12-02T01:00:00Z"), labeled("2026-12-10T01:00:00Z"),
                  labeled("2026-12-12T01:00:00Z", "bug")], "2026-12-24"),
                # The approve job failed on it today.
                ([labeled("2026-11-01T01:00:00Z")], "the next daily run")):
            item = make_item(labels=[plus_two.AUTO_LABEL], timelineItems={"nodes": events})
            self.assertIn("The `major-decision-pending-auto-approve` label approves this on %s." % date,
                          status_text(item))
        # The label was removed.
        self.assertNotIn("approves this on", status_text(make_item(timelineItems={"nodes": events})))
        self.assertNotIn("approves this on", status_text(make_item(labels=[plus_two.AUTO_LABEL])))
        # +2 got there first.
        item = make_item(comment(), labels=[plus_two.AUTO_LABEL], timelineItems={"nodes": events})
        self.assertNotIn("approves this on", status_text(item, ["madolson", "hpatro"]))


class TscTest(unittest.TestCase):
    def test_only_current_maintainers(self):
        self.assertEqual(plus_two.parse_tsc(MAINTAINERS), ["hpatro", "madolson"])

    def test_missing_table_fails(self):
        with self.assertRaises(RuntimeError):
            plus_two.parse_tsc("## Current Committers\n| x | @a | y |\n")


class MainTest(unittest.TestCase):
    """Run main() against a stubbed gh and return the calls that would write."""

    def run_main(self, *argv, item=None, votes=("madolson", "hpatro"), more_reactions=False, fail=None,
                 numbers=(1,), pages=None):
        item = item or make_item(comment())
        writes, pages = [], list(pages or [])

        def gh(*args):
            if args[0] != "graphql":
                writes.append(args)
                if fail and any(fail[0] in arg for arg in args):
                    raise fail[1]
                return None
            if args[2].endswith(plus_two.SEARCH_QUERY):
                query = next(arg for arg in args if arg.startswith("q="))
                searched = set(query.split("label:")[1].split(","))
                found = searched & {label["name"] for label in item["labels"]["nodes"]}
                return {"data": {"search": {"nodes": [{"number": n} for n in numbers if found],
                                            "pageInfo": {"hasNextPage": False}}}}
            if args[2].endswith(plus_two.ITEM_QUERY):
                page = pages.pop(0) if pages else item
                page = dict(page, comments=dict({"pageInfo": {"hasPreviousPage": False}}, **page["comments"]))
                return {"data": {"repository": {"issueOrPullRequest": page}}}
            page = {"hasNextPage": False}
            return {"data": {"node": {
                "up": {"pageInfo": page, "nodes": [{"user": {"login": v}} for v in votes]},
                "down": {"pageInfo": {"hasNextPage": more_reactions}, "nodes": []}}}}

        clock = mock.Mock(wraps=datetime)
        clock.now.return_value = self.now
        argv = ["x", "--repo", "valkey-io/valkey"] + list(argv)
        with mock.patch.object(plus_two, "gh", gh), mock.patch.object(sys, "argv", argv), \
                mock.patch.object(plus_two, "datetime", clock), mock.patch.object(plus_two.time, "sleep") as sleep, \
                mock.patch("builtins.print") as printed, \
                mock.patch("builtins.open", mock.mock_open(read_data=MAINTAINERS)):
            try:
                plus_two.main()
                self.failed = False
            except SystemExit:
                self.failed = True
        self.output = "\n".join(call[0][0] for call in printed.call_args_list)
        self.sleeps = [call[0][0] for call in sleep.call_args_list]
        return writes

    now = DAY_14
    ISSUE = "repos/valkey-io/valkey/issues/1"
    COMMENT = "Approved via +2 (GOVERNANCE.md): @hpatro, @madolson 👍 on %s, no 👎." % URL

    def status(self, item, votes=("hpatro", "madolson"), now=DAY_14):
        tsc = ["hpatro", "madolson"]
        return plus_two.status_comment(
            item, tsc, plus_two.evaluate(item, tsc, lambda _: {"up": votes, "down": []}, now), now)

    def writes(self):
        return [(self.ISSUE + "/labels", "-f", "labels[]=major-decision-approved"),
                (self.ISSUE + "/comments", "-f", "body=" + self.COMMENT),
                (self.ISSUE + "/comments", "-f", "body=" + self.status(make_item(comment()))),
                (self.ISSUE + "/labels/major-decision-pending", "-X", "DELETE")]

    def bot(self, body, created="2026-12-02T12:00:00Z", dbid="77"):
        return dict(comment(body, created, "valkeyrie", "Bot", "s" + dbid), fullDatabaseId=dbid)

    def test_approves(self):
        self.assertEqual(self.run_main(), self.writes())
        self.assertIn("Approved via +2.", self.writes()[2][2])
        self.assertEqual(self.sleeps, [plus_two.SECONDS_BETWEEN_WRITES] * 4)

    def test_dry_run_writes_nothing(self):
        self.assertEqual(self.run_main("--dry-run"), [])
        self.assertIn("1 new, 0 edited, 0 unchanged. Approvals: 1.", self.output)

    def test_item_that_left_pending_after_the_search(self):
        self.assertEqual(self.run_main(item=make_item(comment(), labels=["major-decision-approved"])), [])
        self.assertFalse(self.failed)

    def test_finishes_the_status_of_an_item_approved_by_someone_else(self):
        for old, labels, edits in ((self.status(make_item(comment()), votes=[]), ["major-decision-approved"], 1),
                                   (self.status(make_item(comment())), ["major-decision-approved"], 0),
                                   (self.status(make_item(comment()), votes=[]), [], 0)):
            writes = self.run_main(item=make_item(comment(), self.bot(old), labels=labels))
            self.assertEqual([w[0] for w in writes], ["repos/valkey-io/valkey/issues/comments/77"] * edits)
            if writes:
                body = writes[0][-1][len("body="):]
                self.assertTrue(body.startswith(plus_two.STATUS_PREFIX + "Approved.\n"))
                self.assertEqual(self.run_main(item=make_item(self.bot(body), labels=labels)), [])

    def test_retry_does_not_comment_twice(self):
        item = make_item(comment(), self.bot(self.COMMENT),
                         labels=["major-decision-pending", "major-decision-approved"])
        w = self.writes()
        self.assertEqual(self.run_main(item=item), [w[0], w[2], w[3]])

    def test_posts_then_leaves_it_alone(self):
        item = make_item()
        writes = self.run_main(item=item)
        self.assertEqual(writes, [(self.ISSUE + "/comments", "-f", "body=" + self.status(item))])
        # The next day only the timestamp would differ.
        self.now = DAY_14 + timedelta(days=1)
        item = make_item(self.bot(writes[0][2][len("body="):]))
        self.assertNotEqual(self.status(item, now=self.now), item["comments"]["nodes"][0]["body"])
        self.assertEqual(self.run_main(item=item), [])
        self.assertIn("0 new, 0 edited, 1 unchanged", self.output)

    def test_edits_when_the_status_changes(self):
        item = make_item(comment(), self.bot(self.status(make_item())))
        self.assertEqual(self.run_main(item=item, votes=["hpatro"]), [
            ("repos/valkey-io/valkey/issues/comments/77", "-X", "PATCH", "-f",
             "body=" + self.status(item, votes=["hpatro"]))])

    def test_duplicate_edits_the_oldest_and_reports(self):
        old = self.status(make_item())
        item = make_item(self.bot(old, "2026-12-05T12:00:00Z", "88"), self.bot(old, dbid="77"), comment())
        writes = self.run_main(item=item, votes=[])
        self.assertEqual([w[0] for w in writes], ["repos/valkey-io/valkey/issues/comments/77"])
        self.assertIn("::warning::#1 has a duplicate status comment", self.output)

    def test_marker_from_a_person_is_ignored(self):
        item = make_item(comment(self.status(make_item())))
        self.assertEqual([w[0] for w in self.run_main(item=item, votes=[])], [self.ISSUE + "/comments"])

    def test_status_older_than_the_last_100_comments(self):
        newest, oldest = make_item(comment("LGTM")), make_item(self.bot(self.status(make_item())))
        newest["comments"]["pageInfo"] = {"hasPreviousPage": True, "startCursor": "x"}
        # The reviews run out on the first page, so the second page's copy must not be added again.
        newest["reviews"] = oldest["reviews"] = {"pageInfo": {"hasPreviousPage": False}, "nodes": [comment("LGTM")]}
        self.assertEqual(self.run_main(pages=[newest, oldest]), [])
        self.assertIn("1 unchanged", self.output)

    def test_too_many_reactions_to_read_fails(self):
        self.assertEqual(self.run_main(more_reactions=True), [])
        self.assertTrue(self.failed)

    def test_failures(self):
        self.run_main(fail=("DELETE", RuntimeError("gh: Label does not exist (HTTP 404)")))
        self.assertFalse(self.failed)
        self.assertEqual(self.run_main(fail=(self.COMMENT, RuntimeError("HTTP 502"))), self.writes()[:2])
        self.assertTrue(self.failed)

    def test_one_failure_does_not_stop_the_run_but_a_rate_limit_does(self):
        fail = "/comments"
        self.assertEqual(len(self.run_main(item=make_item(), numbers=(1, 1, 1),
                                           fail=(fail, RuntimeError("HTTP 502")))), 3)
        self.assertEqual(len(self.run_main(item=make_item(), numbers=(1, 1, 1),
                                           fail=(fail, plus_two.RateLimited("HTTP 429")))), 1)
        self.assertTrue(self.failed)


class GhTest(unittest.TestCase):
    LIMITED = "gh: You have exceeded a secondary rate limit. Please wait a few minutes. (HTTP 403)"

    def run_gh(self, *errors):
        results = [subprocess.CompletedProcess([], int(bool(e)), "" if e else "{}", e) for e in errors]
        with mock.patch.object(plus_two.subprocess, "run", side_effect=results), mock.patch("builtins.print"), \
                mock.patch.object(plus_two.time, "sleep") as sleep:
            try:
                return plus_two.gh("x"), [call[0][0] for call in sleep.call_args_list]
            except Exception as error:
                return type(error), [call[0][0] for call in sleep.call_args_list]

    def test_backs_off_when_rate_limited(self):
        self.assertEqual(self.run_gh(self.LIMITED, "gh: slow down (HTTP 429)", ""), ({}, [60, 120]))
        self.assertEqual(self.run_gh(*[self.LIMITED] * 5), (plus_two.RateLimited, [60, 120, 240, 480]))

    def test_does_not_retry_other_errors(self):
        self.assertEqual(self.run_gh("gh: Resource not accessible by integration (HTTP 403)"), (RuntimeError, []))
        self.assertEqual(self.run_gh("gh: Bad Gateway (HTTP 502)"), (RuntimeError, []))


if __name__ == "__main__":
    unittest.main()
