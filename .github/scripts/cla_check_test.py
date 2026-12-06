# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Unit tests for .github/scripts/cla_check.py."""

from __future__ import annotations

import base64
import json
import unittest
from typing import Any

import cla_check


def _encode_doc(doc: dict[str, Any]) -> str:
    return base64.b64encode(json.dumps(doc).encode("utf-8")).decode("ascii")


class FakeGitHubClient:
    """In-memory mock of GitHubClient for testing run_check end-to-end."""

    def __init__(
        self,
        *,
        pr: dict[str, Any],
        commits: list[dict[str, Any]],
        signatures: dict[str, Any] | None = None,
        comments: list[dict[str, Any]] | None = None,
        conflict_once: bool = False,
        pr_sequence: list[dict[str, Any]] | None = None,
        commits_sequence: list[list[dict[str, Any]]] | None = None,
    ) -> None:
        self.pr = pr
        self.pr_sequence = list(pr_sequence) if pr_sequence else []
        self.commits = commits
        self.commits_sequence = (
            [list(c) for c in commits_sequence] if commits_sequence else []
        )
        self.signatures = signatures
        self.sig_sha = "sha-initial" if signatures is not None else None
        self.comments = list(comments or [])
        self.conflict_once = conflict_once
        self.statuses: list[dict[str, Any]] = []
        self.puts: list[dict[str, Any]] = []
        self.posted_comments: list[str] = []
        self.patched_comments: list[tuple[int, str]] = []

    def request(
        self,
        method: str,
        path: str,
        payload: dict[str, Any] | None = None,
    ) -> tuple[Any, dict[str, str]]:
        if method == "GET" and "/pulls/" in path and "/commits" not in path:
            if self.pr_sequence:
                return self.pr_sequence.pop(0), {}
            return self.pr, {}
        if method == "GET" and "/contents/" in path:
            if self.signatures is None:
                raise cla_check.GitHubError(404, "Not Found")
            return {
                "content": _encode_doc(self.signatures),
                "sha": self.sig_sha,
            }, {}
        if method == "PUT" and "/contents/" in path:
            assert payload is not None
            if self.conflict_once:
                self.conflict_once = False
                self.sig_sha = "sha-concurrent"
                raise cla_check.GitHubError(409, "Conflict")
            decoded = json.loads(
                base64.b64decode(payload["content"]).decode("utf-8")
            )
            self.signatures = decoded
            self.sig_sha = f"sha-updated-{len(self.puts)}"
            self.puts.append(payload)
            return {"content": {"sha": self.sig_sha}}, {}
        if method == "POST" and "/statuses/" in path:
            assert payload is not None
            sha = path.rsplit("/", 1)[1]
            self.statuses.append({**payload, "sha": sha})
            return {}, {}
        if method == "POST" and path.endswith("/comments"):
            assert payload is not None
            body = payload["body"]
            self.posted_comments.append(body)
            self.comments.append(
                {
                    "id": 900 + len(self.comments),
                    "user": {"login": "github-actions[bot]"},
                    "body": body,
                }
            )
            return {}, {}
        if method == "PATCH" and "/issues/comments/" in path:
            assert payload is not None
            cid = int(path.rsplit("/", 1)[1])
            self.patched_comments.append((cid, payload["body"]))
            return {}, {}
        raise AssertionError(f"Unexpected request: {method} {path}")

    def get_paginated(self, path: str) -> list[Any]:
        if "/commits" in path:
            if self.commits_sequence:
                return self.commits_sequence.pop(0)
            return list(self.commits)
        if "/comments" in path:
            return list(self.comments)
        raise AssertionError(f"Unexpected paginated GET: {path}")


def _make_config(event_name: str = "pull_request_target") -> cla_check.Config:
    return cla_check.Config(
        token="test-token",
        repository="owner/repo",
        event_name=event_name,
        event_path="/unused",
        document_url="https://github.com/owner/repo/blob/master/CLA.md",
        allowlist=("owner", "dependabot[bot]", "*[bot]"),
    )


def _make_pr(
    login: str = "alice",
    user_id: int = 101,
    state: str = "open",
    number: int = 42,
) -> dict[str, Any]:
    return {
        "number": number,
        "state": state,
        "head": {"sha": "deadbeef"},
        "base": {"repo": {"id": 555}},
        "user": {"login": login, "id": user_id},
    }


def _make_commit(
    login: str | None = "alice",
    user_id: int | None = 101,
    email: str = "alice@example.com",
    sha: str = "deadbeef",
) -> dict[str, Any]:
    author = {"login": login, "id": user_id} if login and user_id else None
    return {
        "sha": sha,
        "author": author,
        "commit": {"author": {"name": login or "Unknown", "email": email}},
    }


class HelperUnitTests(unittest.TestCase):
    def test_sign_phrase_matching_and_quote_exclusion(self) -> None:
        phrase = cla_check.DEFAULT_SIGN_PHRASE
        self.assertTrue(cla_check.comment_matches_sign_phrase(phrase, phrase))
        self.assertTrue(
            cla_check.comment_matches_sign_phrase(f"  `{phrase}.`  ", phrase)
        )
        self.assertTrue(
            cla_check.comment_matches_sign_phrase(
                f"Thanks!\n{phrase.lower()}!\n", phrase
            )
        )
        # Quoted lines (e.g., replying to the bot prompt) must NOT count.
        self.assertFalse(
            cla_check.comment_matches_sign_phrase(f"> {phrase}", phrase)
        )
        self.assertFalse(
            cla_check.comment_matches_sign_phrase("Looks good to me", phrase)
        )

    def test_recheck_matching(self) -> None:
        self.assertTrue(cla_check.comment_is_recheck("recheck"))
        self.assertTrue(cla_check.comment_is_recheck("  `RECHECK`  "))
        self.assertFalse(cla_check.comment_is_recheck("> recheck"))
        self.assertFalse(cla_check.comment_is_recheck("please recheck later"))

    def test_allowlist_case_insensitive_and_glob(self) -> None:
        allow = ("joelbenway", "dependabot[bot]", "my-bot-*")
        self.assertTrue(cla_check.is_allowlisted("JoelBenway", allow))
        self.assertTrue(cla_check.is_allowlisted("dependabot[bot]", allow))
        self.assertTrue(cla_check.is_allowlisted("my-bot-ci", allow))
        self.assertFalse(cla_check.is_allowlisted("external-user", allow))

    def test_parse_next_link(self) -> None:
        header = (
            '<https://api.github.com/items?page=2>; rel="next", '
            '<https://api.github.com/items?page=5>; rel="last"'
        )
        self.assertEqual(
            cla_check._parse_next_link(header),
            "https://api.github.com/items?page=2",
        )
        self.assertIsNone(
            cla_check._parse_next_link(
                '<https://api.github.com/items?page=1>; rel="prev"'
            )
        )

    def test_config_from_env(self) -> None:
        cfg = cla_check.Config.from_env(
            {
                "GITHUB_TOKEN": "tok",
                "GITHUB_REPOSITORY": "joelbenway/lob",
                "GITHUB_EVENT_NAME": "pull_request_target",
                "GITHUB_EVENT_PATH": "/tmp/event.json",
                "CLA_PATH_TO_DOCUMENT": "https://example.com/CLA.md",
                "CLA_ALLOWLIST": "JoelBenway, dependabot[bot], ",
            }
        )
        self.assertEqual(cfg.allowlist, ("joelbenway", "dependabot[bot]"))
        self.assertEqual(cfg.storage_repository, "joelbenway/lob")
        self.assertEqual(cfg.branch, "cla-signatures")


class RunCheckFlowTests(unittest.TestCase):
    def test_allowlisted_author_passes_without_commenting(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="owner", user_id=1),
            commits=[_make_commit(login="owner", user_id=1)],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 0)
        self.assertEqual(client.statuses[-1]["state"], "success")
        self.assertEqual(client.posted_comments, [])

    def test_unsigned_pr_fails_and_posts_comment(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 1)
        self.assertEqual(client.statuses[-1]["state"], "failure")
        self.assertEqual(len(client.posted_comments), 1)
        self.assertIn("@alice", client.posted_comments[0])
        self.assertIn(cla_check.COMMENT_MARKER, client.posted_comments[0])

    def test_existing_bot_comment_is_updated_not_duplicated(self) -> None:
        existing = [
            {
                "id": 77,
                "user": {"login": "github-actions[bot]"},
                "body": f"{cla_check.COMMENT_MARKER}\nold text",
            }
        ]
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
            comments=existing,
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 1)
        self.assertEqual(client.posted_comments, [])
        self.assertEqual(len(client.patched_comments), 1)
        self.assertEqual(client.patched_comments[0][0], 77)

    def test_spoofed_marker_from_non_bot_is_ignored(self) -> None:
        existing = [
            {
                "id": 88,
                "user": {"login": "mallory"},
                "body": f"{cla_check.COMMENT_MARKER}\nfake",
            }
        ]
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
            comments=existing,
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 1)
        self.assertEqual(client.patched_comments, [])
        self.assertEqual(len(client.posted_comments), 1)

    def test_sign_comment_records_signature_and_passes(self) -> None:
        existing = [
            {
                "id": 77,
                "user": {"login": "github-actions[bot]"},
                "body": f"{cla_check.COMMENT_MARKER}\nPending",
            }
        ]
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
            comments=existing,
        )
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 999,
                "user": {"login": "alice", "id": 101},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 0)
        self.assertEqual(client.statuses[-1]["state"], "success")
        self.assertEqual(len(client.puts), 1)
        signed = client.signatures["signedContributors"]
        self.assertEqual(len(signed), 1)
        self.assertEqual(signed[0]["name"], "alice")
        self.assertEqual(signed[0]["id"], 101)
        self.assertEqual(signed[0]["comment_id"], 999)
        self.assertEqual(signed[0]["repoId"], 555)
        self.assertEqual(signed[0]["pullRequestNo"], 42)
        self.assertEqual(len(client.patched_comments), 1)
        self.assertIn("have signed", client.patched_comments[0][1])

    def test_third_party_cannot_sign_for_pr_author(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
        )
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 999,
                "user": {"login": "bob", "id": 202},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 1)
        self.assertEqual(client.puts, [])
        self.assertEqual(client.signatures["signedContributors"], [])

    def test_multi_author_pr_requires_all_contributors(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[
                _make_commit(login="alice", user_id=101),
                _make_commit(login="bob", user_id=202),
            ],
            signatures={"signedContributors": []},
        )
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 500,
                "user": {"login": "alice", "id": 101},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 1)
        self.assertEqual(len(client.puts), 1)
        self.assertIn("@bob", client.posted_comments[-1])
        self.assertIn("**Already signed:** @alice", client.posted_comments[-1])

    def test_409_conflict_retries_cleanly(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
            conflict_once=True,
        )
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 501,
                "user": {"login": "alice", "id": 101},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 0)
        self.assertEqual(len(client.puts), 1)
        self.assertEqual(client.puts[0]["sha"], "sha-concurrent")

    def test_missing_cla_json_404_creates_file(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures=None,
        )
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 502,
                "user": {"login": "alice", "id": 101},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 0)
        self.assertNotIn("sha", client.puts[0])

    def test_unlinked_commit_author_fails_check(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="owner", user_id=1),
            commits=[_make_commit(login=None, user_id=None, email="anon@local")],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 1)
        self.assertIn("anon@local", client.posted_comments[0])

    def test_closed_pr_and_non_pr_issue_are_ignored(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101, state="closed"),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
        )
        rc_closed = cla_check.run_check(
            _make_config("issue_comment"),
            client,
            {
                "issue": {"number": 42, "pull_request": {"url": "..."}},
                "comment": {
                    "id": 600,
                    "user": {"login": "alice", "id": 101},
                    "body": cla_check.DEFAULT_SIGN_PHRASE,
                },
            },
        )
        self.assertEqual(rc_closed, 0)
        self.assertEqual(client.statuses, [])

        rc_issue = cla_check.run_check(
            _make_config("issue_comment"),
            client,
            {
                "issue": {"number": 99},
                "comment": {
                    "id": 601,
                    "user": {"login": "alice", "id": 101},
                    "body": cla_check.DEFAULT_SIGN_PHRASE,
                },
            },
        )
        self.assertEqual(rc_issue, 0)
        self.assertEqual(client.statuses, [])

    def test_renamed_user_matches_by_id(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice-new-handle", user_id=101),
            commits=[_make_commit(login="alice-new-handle", user_id=101)],
            signatures={"signedContributors": [{"name": "alice", "id": 101}]},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 0)
        self.assertEqual(client.statuses[-1]["state"], "success")

    def test_truncated_commit_list_over_250_fails(self) -> None:
        pr = _make_pr(login="owner", user_id=1)
        pr["commits"] = 251
        commits = [_make_commit(login="owner", user_id=1)] * 250
        client = FakeGitHubClient(
            pr=pr,
            commits=commits,
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 1)
        self.assertEqual(client.statuses[-1]["state"], "failure")
        self.assertIn("251 commits", client.posted_comments[0])

        # Exactly 250 commits reported and 250 returned is complete.
        pr_exact = _make_pr(login="owner", user_id=1)
        pr_exact["commits"] = 250
        self.assertFalse(cla_check.is_commit_list_truncated(pr_exact, commits))
        # Missing `commits` count falls back conservatively at 250.
        self.assertTrue(
            cla_check.is_commit_list_truncated(
                _make_pr(login="owner", user_id=1), commits
            )
        )

    def test_head_sha_change_mid_fetch_retries_and_binds_new_sha(self) -> None:
        pr_old = _make_pr(login="owner", user_id=1)
        pr_old["head"]["sha"] = "sha-old"
        pr_new = _make_pr(login="owner", user_id=1)
        pr_new["head"]["sha"] = "sha-new"
        client = FakeGitHubClient(
            pr=pr_new,
            pr_sequence=[pr_old, pr_new, pr_new, pr_new],
            commits=[_make_commit(login="owner", user_id=1, sha="sha-new")],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 0)
        self.assertEqual(len(client.statuses), 1)
        self.assertEqual(client.statuses[0]["sha"], "sha-new")
        self.assertEqual(client.statuses[0]["state"], "success")

    def test_commit_list_mismatched_tip_sha_retries_until_bound(self) -> None:
        pr = _make_pr(login="owner", user_id=1)
        pr["head"]["sha"] = "sha-expected"
        client = FakeGitHubClient(
            pr=pr,
            commits=[_make_commit(login="owner", user_id=1, sha="sha-expected")],
            commits_sequence=[
                [_make_commit(login="owner", user_id=1, sha="sha-other")],
                [_make_commit(login="owner", user_id=1, sha="sha-expected")],
            ],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 0)
        self.assertEqual(client.commits_sequence, [])
        self.assertEqual(len(client.statuses), 1)
        self.assertEqual(client.statuses[0]["sha"], "sha-expected")
        self.assertEqual(client.statuses[0]["state"], "success")

    def test_head_sha_keeps_changing_skips_stale_status(self) -> None:
        prs = []
        for idx in range(cla_check.MAX_HEAD_FETCH_RETRIES * 2):
            snap = _make_pr(login="owner", user_id=1)
            snap["head"]["sha"] = f"sha-{idx}"
            prs.append(snap)
        client = FakeGitHubClient(
            pr=prs[-1],
            pr_sequence=prs,
            commits=[_make_commit(login="owner", user_id=1)],
            signatures={"signedContributors": []},
        )
        rc = cla_check.run_check(
            _make_config("pull_request_target"),
            client,
            {"pull_request": {"number": 42}},
        )
        self.assertEqual(rc, 0)
        self.assertEqual(client.statuses, [])

    def test_recheck_recovers_historical_signing_comment(self) -> None:
        existing_comments = [
            {
                "id": 77,
                "user": {"login": "github-actions[bot]"},
                "body": f"{cla_check.COMMENT_MARKER}\nPending",
            },
            {
                "id": 80,
                "user": {"login": "bob", "id": 202},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
                "created_at": "2026-12-05T10:00:00Z",
            },
            {
                "id": 81,
                "user": {"login": "alice", "id": 101},
                "body": f"> {cla_check.DEFAULT_SIGN_PHRASE}",
                "created_at": "2026-12-05T10:01:00Z",
            },
            {
                "id": 82,
                "user": {"login": "alice", "id": 101},
                "body": cla_check.DEFAULT_SIGN_PHRASE,
                "created_at": "2026-12-05T10:02:00Z",
            },
        ]
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
            comments=existing_comments,
        )
        recheck_event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 90,
                "user": {"login": "owner", "id": 1},
                "body": "recheck",
            },
        }
        rc = cla_check.run_check(
            _make_config("issue_comment"), client, recheck_event
        )
        self.assertEqual(rc, 0)
        self.assertEqual(client.statuses[-1]["state"], "success")
        signed = client.signatures["signedContributors"]
        self.assertEqual(len(signed), 1)
        self.assertEqual(signed[0]["name"], "alice")
        self.assertEqual(signed[0]["id"], 101)
        self.assertEqual(signed[0]["comment_id"], 82)
        self.assertEqual(signed[0]["created_at"], "2026-12-05T10:02:00Z")
        self.assertEqual(len(client.patched_comments), 1)
        self.assertIn("have signed", client.patched_comments[0][1])

    def test_non_signing_comment_still_evaluates_pr_without_recording(self) -> None:
        client = FakeGitHubClient(
            pr=_make_pr(login="alice", user_id=101),
            commits=[_make_commit(login="alice", user_id=101)],
            signatures={"signedContributors": []},
        )
        # Admitted by workflow `contains(...)` gate (quoted phrase), but must
        # NOT record a signature and MUST still evaluate the PR head status.
        event = {
            "issue": {"number": 42, "pull_request": {"url": "..."}},
            "comment": {
                "id": 95,
                "user": {"login": "alice", "id": 101},
                "body": f"> {cla_check.DEFAULT_SIGN_PHRASE}",
            },
        }
        rc = cla_check.run_check(_make_config("issue_comment"), client, event)
        self.assertEqual(rc, 1)
        self.assertEqual(client.puts, [])
        self.assertEqual(len(client.statuses), 1)
        self.assertEqual(client.statuses[0]["state"], "failure")
        self.assertEqual(client.statuses[0]["sha"], "deadbeef")


if __name__ == "__main__":
    unittest.main()

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
