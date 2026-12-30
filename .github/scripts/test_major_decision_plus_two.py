#!/usr/bin/env python3
"""Offline tests: python3 .github/scripts/test_major_decision_plus_two.py"""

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
CALL = "## MAJOR DECISION: Please :+1:/:-1:\n\nAdds a config."
URL = "https://github.com/valkey-io/valkey/issues/1#issuecomment-1"

# https://github.com/valkey-io/valkey/issues/1108#issuecomment-2426925848
CALL_1108 = ("@valkey-io/core-team Vote about this high level decision.\r\n\r\n"
             "Support all minors of immediate previous major version.")
# https://github.com/valkey-io/valkey/pull/5201#issuecomment-6916471393
CALL_5201 = ("@valkey-io/core-team For the major decision of adding the config `cluster-voter yes|no|auto` "
             "with `auto` being the default and legacy behavior, TSC members vote 👍 / 👎.")


def comment(body=CALL, created=CALLED, login="madolson", typename="User", cid="c1"):
    return {"id": cid, "url": URL, "body": body, "createdAt": created,
            "author": {"login": login, "__typename": typename}}


def make_item(*comments, labels=("major-decision-pending",), **fields):
    item = {"number": 1, "title": "Add a config", "state": "OPEN", "author": {"login": "someone"},
            "labels": {"nodes": [{"name": name} for name in labels]},
            "comments": {"nodes": list(comments)}}
    item.update(fields)
    return item


def evaluate(item, up=(), down=(), now=DAY_14, reactions=None):
    reactions = reactions or {"c1": {"up": up, "down": down}}
    return plus_two.evaluate(item, TSC, reactions.__getitem__, now)


class EvaluateTest(unittest.TestCase):
    def assertSkipped(self, result, reason):
        self.assertFalse(result[0])
        self.assertIn(reason, result[1])

    def test_1108_passes(self):
        result = evaluate(make_item(comment(CALL_1108, "2024-10-21T14:55:04Z")),
                          up=["zuiderkwast", "enjoy-binbin", "madolson", "bbarani"])
        self.assertTrue(result[0])
        self.assertEqual(result[3], ["enjoy-binbin", "madolson", "zuiderkwast"])

    def test_5201_is_blocked_by_a_tsc_downvote(self):
        self.assertSkipped(evaluate(make_item(comment(CALL_5201, "2026-11-16T12:30:41Z", "zuiderkwast")),
                                    up=["zuiderkwast", "hpatro"], down=["madolson"]), "TSC 👎")

    def test_downvote_after_the_call_blocks(self):
        item = make_item(comment())
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])
        self.assertSkipped(evaluate(item, up=["madolson", "hpatro"], down=["PingXie"]), "TSC 👎")

    def test_only_tsc_reactions_count(self):
        self.assertSkipped(evaluate(make_item(comment()), up=["madolson", "bbarani"]), "fewer than 2")
        self.assertTrue(evaluate(make_item(comment()), up=["madolson", "PingXie"], down=["bbarani"])[0])

    def test_tsc_author_counts_only_with_a_reaction(self):
        item = make_item(comment(), author={"login": "hpatro"})
        self.assertSkipped(evaluate(item, up=["madolson"]), "fewer than 2")
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])

    def test_voting_period(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(comment()), now=DAY_14 - timedelta(days=1), **votes), "13 days old")
        self.assertSkipped(evaluate(make_item(comment()), now=DAY_14 - timedelta(seconds=1), **votes), "13 days old")
        self.assertTrue(evaluate(make_item(comment()), now=DAY_14, **votes)[0])

    def test_no_vote_comment(self):
        self.assertSkipped(evaluate(make_item(comment("LGTM")), up=["madolson", "hpatro"]), "no vote comment")

    def test_quoted_call_is_not_a_call(self):
        self.assertSkipped(evaluate(make_item(comment("> " + CALL_5201 + "\n\nI'm not for it.")),
                                    up=["madolson", "hpatro"]), "no vote comment")

    def test_bot_call_is_not_a_call(self):
        self.assertSkipped(evaluate(make_item(comment(typename="Bot")), up=["madolson", "hpatro"]), "no vote comment")

    def test_call_from_outside_the_tsc(self):
        self.assertSkipped(evaluate(make_item(comment(login="bbarani")), up=["madolson", "hpatro"]),
                           "not called by the TSC")

    def test_moved_back_to_pending_needs_a_new_call(self):
        call = comment()
        posted = comment(plus_two.approval_comment(call, ["hpatro", "madolson"]), login="valkeyrie", typename="Bot")
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(call, posted), **votes), "needs a new vote call")
        # The same text from a person doesn't count.
        self.assertTrue(evaluate(make_item(call, comment(posted["body"])), **votes)[0])

    def test_latest_call_wins(self):
        item = make_item(comment(cid="old"), comment(created="2026-12-10T12:00:00Z", cid="new"))
        votes = {"up": ["madolson", "hpatro"], "down": []}
        self.assertSkipped(evaluate(item, reactions={"old": votes, "new": votes}), "5 days old")

    def test_review_call(self):
        item = make_item(reviews={"nodes": [comment(created=None, cid="pending"), comment()]}, files={"nodes": []})
        self.assertTrue(evaluate(item, up=["madolson", "hpatro"])[0])

    def test_labels_and_state(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertTrue(evaluate(make_item(comment(), labels=["major-decision-pending-auto-approve"]), **votes)[0])
        self.assertSkipped(evaluate(make_item(comment(), labels=[
            "major-decision-pending", "major-decision-deferred"]), **votes), "deferred")
        self.assertSkipped(evaluate(make_item(comment(), labels=[]), **votes), "not an open pending decision")
        self.assertSkipped(evaluate(make_item(comment(), state="CLOSED"), **votes), "not an open pending decision")

    def test_governance_decisions_cannot_use_plus_two(self):
        votes = {"up": ["madolson", "hpatro"]}
        self.assertSkipped(evaluate(make_item(comment(), title="Amend governance"), **votes), "governance")
        self.assertSkipped(evaluate(make_item(comment(), files={"nodes": [{"path": "GOVERNANCE.md"}]}), **votes),
                           "governance")


class VoteCallTest(unittest.TestCase):
    def test_calls(self):
        for body in (CALL, CALL_1108, CALL_5201,
                     "@valkey-io/core-team Please vote if you are comfortable with this field, Thanks",
                     "I will flag it as \"major-decision\" and ask @valkey-io/core-team to +/-1.",
                     "Makes sense to me.\n\n@valkey-io/core-team Major decision (👍 / 👎).",
                     "Please vote 👍 / 👎 on this field"):
            self.assertTrue(plus_two.is_vote_call(body), body)

    def test_not_calls(self):
        for body in (None, "", "@zuiderkwast @ranshid can you vote on this?",
                     "@ranshid please vote on the decision above",
                     "I would vote for adding the `FORCE` extra argument.",
                     "@valkey-io/core-team my vote is 👍",
                     "@ranshid Why is this a major decision?",
                     "major-decision-pending since last week, see the meeting notes."):
            self.assertFalse(plus_two.is_vote_call(body), body)


class TscTest(unittest.TestCase):
    def test_only_current_maintainers(self):
        self.assertEqual(plus_two.parse_tsc(MAINTAINERS), ["hpatro", "madolson"])

    def test_missing_table_fails(self):
        with self.assertRaises(RuntimeError):
            plus_two.parse_tsc("## Current Committers\n| x | @a | y |\n")


class MainTest(unittest.TestCase):
    """Run main() against a stubbed gh and return the calls that would write."""

    def run_main(self, *argv, reread=None, comments=(), labels=("major-decision-pending",), more_reactions=False, fail=None):
        item = make_item(comment(created="2024-10-21T14:55:04Z"), *comments, labels=labels)
        writes = []

        def gh(*args):
            if args[0] != "graphql":
                writes.append(args)
                if fail and fail[0] in args:
                    raise RuntimeError(fail[1])
                return None
            if args[2].endswith(plus_two.SEARCH_QUERY):
                return {"data": {"search": {"nodes": [item], "pageInfo": {"hasNextPage": False}}}}
            if args[2].endswith(plus_two.ITEM_QUERY):
                return {"data": {"repository": {"issueOrPullRequest": reread or item}}}
            page = {"hasNextPage": False}
            return {"data": {"node": {
                "up": {"pageInfo": page, "nodes": [{"user": {"login": v}} for v in ("madolson", "hpatro")]},
                "down": {"pageInfo": {"hasNextPage": more_reactions}, "nodes": []}}}}

        argv = ["x", "--repo", "valkey-io/valkey"] + list(argv)
        with mock.patch.object(plus_two, "gh", gh), mock.patch.object(sys, "argv", argv), \
                mock.patch("builtins.print"), mock.patch("builtins.open", mock.mock_open(read_data=MAINTAINERS)):
            try:
                plus_two.main()
                self.failed = False
            except SystemExit:
                self.failed = True
        return writes

    ISSUE = "repos/valkey-io/valkey/issues/1"
    COMMENT = "Approved via +2 (GOVERNANCE.md): @hpatro, @madolson 👍 on %s, no 👎." % URL
    WRITES = [(ISSUE + "/labels", "-f", "labels[]=major-decision-approved"),
              (ISSUE + "/comments", "-f", "body=" + COMMENT),
              (ISSUE + "/labels/major-decision-pending", "-X", "DELETE")]

    def test_approves(self):
        self.assertEqual(self.run_main(), self.WRITES)

    def test_dry_run_writes_nothing(self):
        self.assertEqual(self.run_main("--dry-run"), [])

    def test_change_before_the_reread_blocks(self):
        reread = make_item(comment(created="2024-10-21T14:55:04Z"), labels=["major-decision-deferred"])
        self.assertEqual(self.run_main(reread=reread), [])

    def test_retry_does_not_comment_twice(self):
        posted = comment(self.COMMENT, typename="Bot", cid="c2")
        self.assertEqual(self.run_main(comments=[posted], labels=["major-decision-pending", "major-decision-approved"]),
                         [self.WRITES[0], self.WRITES[2]])

    def test_too_many_reactions_to_read_fails(self):
        self.assertEqual(self.run_main(more_reactions=True), [])
        self.assertTrue(self.failed)

    def test_failures(self):
        self.run_main(fail=("DELETE", "gh: Label does not exist (HTTP 404)"))
        self.assertFalse(self.failed)
        self.assertEqual(self.run_main(fail=("body=" + self.COMMENT, "HTTP 502")), self.WRITES[:2])
        self.assertTrue(self.failed)


if __name__ == "__main__":
    unittest.main()
