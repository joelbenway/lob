#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information
"""Zero-dependency Contributor License Agreement (CLA) check for GitHub Actions.

Drop-in compatible with contributor-assistant/github-action's
`signedContributors` JSON schema. Configured purely via environment variables
so it can be extracted into a standalone composite GitHub Action without code
changes.
"""

from __future__ import annotations

import base64
import dataclasses
import json
import os
import re
import sys
import urllib.error
import urllib.parse
import urllib.request
from datetime import datetime, timezone
from typing import Any

COMMENT_MARKER = "<!-- cla-check:marker -->"
DEFAULT_SIGN_PHRASE = "I have read the CLA Document and I hereby sign the CLA"
DEFAULT_SIGNATURE_PATH = "signatures/version-1.0/cla.json"
DEFAULT_BRANCH = "cla-signatures"
DEFAULT_STATUS_CONTEXT = "CLA"
DEFAULT_API_URL = "https://api.github.com"
MAX_PUT_RETRIES = 3
MAX_PR_COMMITS_REST = 250
MAX_HEAD_FETCH_RETRIES = 3


@dataclasses.dataclass(frozen=True)
class Config:
    token: str
    repository: str
    event_name: str
    event_path: str
    document_url: str
    signature_path: str = DEFAULT_SIGNATURE_PATH
    branch: str = DEFAULT_BRANCH
    remote_repository: str = ""
    allowlist: tuple[str, ...] = ()
    sign_phrase: str = DEFAULT_SIGN_PHRASE
    status_context: str = DEFAULT_STATUS_CONTEXT
    api_url: str = DEFAULT_API_URL

    @property
    def storage_repository(self) -> str:
        return self.remote_repository or self.repository

    @classmethod
    def from_env(cls, env: dict[str, str] | None = None) -> Config:
        source = os.environ if env is None else env

        def require(name: str) -> str:
            value = source.get(name, "").strip()
            if not value:
                raise ValueError(f"Missing required environment variable: {name}")
            return value

        raw_allowlist = source.get("CLA_ALLOWLIST", "")
        allowlist = tuple(
            entry.strip().lower()
            for entry in raw_allowlist.split(",")
            if entry.strip()
        )
        return cls(
            token=require("GITHUB_TOKEN"),
            repository=require("GITHUB_REPOSITORY"),
            event_name=require("GITHUB_EVENT_NAME"),
            event_path=require("GITHUB_EVENT_PATH"),
            document_url=require("CLA_PATH_TO_DOCUMENT"),
            signature_path=source.get(
                "CLA_PATH_TO_SIGNATURES", DEFAULT_SIGNATURE_PATH
            ).strip()
            or DEFAULT_SIGNATURE_PATH,
            branch=source.get("CLA_BRANCH", DEFAULT_BRANCH).strip() or DEFAULT_BRANCH,
            remote_repository=source.get("CLA_REMOTE_REPOSITORY", "").strip(),
            allowlist=allowlist,
            sign_phrase=source.get("CLA_SIGN_PHRASE", DEFAULT_SIGN_PHRASE).strip()
            or DEFAULT_SIGN_PHRASE,
            status_context=source.get(
                "CLA_STATUS_CONTEXT", DEFAULT_STATUS_CONTEXT
            ).strip()
            or DEFAULT_STATUS_CONTEXT,
            api_url=source.get("GITHUB_API_URL", DEFAULT_API_URL).strip().rstrip("/")
            or DEFAULT_API_URL,
        )


@dataclasses.dataclass(frozen=True)
class Contributor:
    login: str
    user_id: int


class GitHubError(RuntimeError):
    def __init__(self, status: int, message: str) -> None:
        super().__init__(f"GitHub API HTTP {status}: {message}")
        self.status = status


class GitHubClient:
    """Minimal GitHub REST v3 client backed by Python stdlib urllib."""

    def __init__(self, token: str, api_url: str = DEFAULT_API_URL) -> None:
        self._token = token
        self._api_url = api_url.rstrip("/")

    def request(
        self,
        method: str,
        path: str,
        payload: dict[str, Any] | None = None,
    ) -> tuple[Any, dict[str, str]]:
        url = (
            path
            if path.startswith(("http://", "https://"))
            else f"{self._api_url}{path}"
        )
        data = None
        headers = {
            "Accept": "application/vnd.github+json",
            "Authorization": f"Bearer {self._token}",
            "User-Agent": "lob-cla-check",
            "X-GitHub-Api-Version": "2022-11-28",
        }
        if payload is not None:
            data = json.dumps(payload).encode("utf-8")
            headers["Content-Type"] = "application/json"

        req = urllib.request.Request(url, data=data, headers=headers, method=method)
        try:
            with urllib.request.urlopen(req, timeout=30) as resp:
                raw = resp.read().decode("utf-8")
                resp_headers = {k.lower(): v for k, v in resp.headers.items()}
                return (json.loads(raw) if raw else None), resp_headers
        except urllib.error.HTTPError as exc:
            body = exc.read().decode("utf-8", errors="replace")
            raise GitHubError(exc.code, body) from exc

    def get_paginated(self, path: str) -> list[Any]:
        results: list[Any] = []
        next_url: str | None = path
        while next_url:
            page, headers = self.request("GET", next_url)
            if isinstance(page, list):
                results.extend(page)
            next_url = _parse_next_link(headers.get("link", ""))
        return results


def _parse_next_link(link_header: str) -> str | None:
    for part in link_header.split(","):
        match = re.match(r'\s*<([^>]+)>;\s*rel="next"\s*', part)
        if match:
            return match.group(1)
    return None


def is_allowlisted(login: str, allowlist: tuple[str, ...]) -> bool:
    """Case-insensitive match where only `*` acts as a wildcard.

    Using regex over escaped patterns ensures literal brackets such as
    `dependabot[bot]` or `*[bot]` are never misinterpreted as character classes.
    """
    lowered = login.lower()
    for pattern in allowlist:
        regex = "^" + re.escape(pattern.lower()).replace(r"\*", ".*") + "$"
        if re.match(regex, lowered):
            return True
    return False


def _normalize_line(line: str) -> str:
    stripped = line.strip().strip("`\"'").strip()
    stripped = re.sub(r"[.!]+$", "", stripped).strip()
    stripped = re.sub(r"\s+", " ", stripped)
    return stripped.lower()


def comment_matches_sign_phrase(body: str, sign_phrase: str) -> bool:
    target = _normalize_line(sign_phrase)
    if not target:
        return False
    for raw_line in body.splitlines():
        if raw_line.lstrip().startswith(">"):
            continue
        if _normalize_line(raw_line) == target:
            return True
    return False


def comment_is_recheck(body: str) -> bool:
    for raw_line in body.splitlines():
        if raw_line.lstrip().startswith(">"):
            continue
        if _normalize_line(raw_line) == "recheck":
            return True
    return False


def collect_pr_contributors(
    pr: dict[str, Any],
    commits: list[dict[str, Any]],
    allowlist: tuple[str, ...],
) -> tuple[list[Contributor], list[str]]:
    """Return deduplicated non-allowlisted GitHub contributors and unlinked authors."""
    by_id: dict[int, Contributor] = {}
    unlinked: list[str] = []

    pr_user = pr.get("user")
    if isinstance(pr_user, dict) and pr_user.get("login") and pr_user.get("id"):
        login = str(pr_user["login"])
        if not is_allowlisted(login, allowlist):
            uid = int(pr_user["id"])
            by_id[uid] = Contributor(login=login, user_id=uid)

    for commit in commits:
        author = commit.get("author")
        if isinstance(author, dict) and author.get("login") and author.get("id"):
            login = str(author["login"])
            if not is_allowlisted(login, allowlist):
                uid = int(author["id"])
                by_id.setdefault(uid, Contributor(login=login, user_id=uid))
            continue

        git_author = (commit.get("commit") or {}).get("author") or {}
        label = (
            git_author.get("email")
            or git_author.get("name")
            or commit.get("sha", "unknown")[:12]
        )
        if label not in unlinked:
            unlinked.append(str(label))

    return list(by_id.values()), unlinked


def has_signed(contributor: Contributor, signed_entries: list[dict[str, Any]]) -> bool:
    for entry in signed_entries:
        entry_id = entry.get("id")
        if entry_id is not None and int(entry_id) == contributor.user_id:
            return True
        entry_name = entry.get("name")
        if entry_id is None and isinstance(entry_name, str):
            if entry_name.lower() == contributor.login.lower():
                return True
    return False


def load_signatures(
    client: GitHubClient, config: Config
) -> tuple[dict[str, Any], str | None]:
    encoded_path = urllib.parse.quote(config.signature_path, safe="/")
    ref = urllib.parse.quote(config.branch, safe="")
    path = f"/repos/{config.storage_repository}/contents/{encoded_path}?ref={ref}"
    try:
        data, _ = client.request("GET", path)
    except GitHubError as exc:
        if exc.status == 404:
            return {"signedContributors": []}, None
        raise

    raw_b64 = data.get("content", "")
    decoded = base64.b64decode(raw_b64).decode("utf-8")
    parsed = json.loads(decoded) if decoded.strip() else {}
    if not isinstance(parsed, dict) or not isinstance(
        parsed.get("signedContributors"), list
    ):
        raise ValueError(
            f"Invalid signature JSON format in {config.signature_path} "
            f"on branch {config.branch}"
        )
    return parsed, data.get("sha")


def record_signature(
    client: GitHubClient,
    config: Config,
    contributor: Contributor,
    comment_id: int,
    repo_id: int,
    pr_number: int,
    now_iso: str | None = None,
) -> dict[str, Any]:
    """Append contributor signature to cla.json with optimistic 409 retry."""
    encoded_path = urllib.parse.quote(config.signature_path, safe="/")
    put_path = f"/repos/{config.storage_repository}/contents/{encoded_path}"
    timestamp = now_iso or datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    for attempt in range(MAX_PUT_RETRIES):
        doc, sha = load_signatures(client, config)
        entries = doc["signedContributors"]
        if has_signed(contributor, entries):
            return doc

        entries.append(
            {
                "name": contributor.login,
                "id": contributor.user_id,
                "comment_id": comment_id,
                "created_at": timestamp,
                "repoId": repo_id,
                "pullRequestNo": pr_number,
            }
        )
        encoded = base64.b64encode(
            (json.dumps(doc, indent=2) + "\n").encode("utf-8")
        ).decode("ascii")
        payload: dict[str, Any] = {
            "message": f"@{contributor.login} has signed the CLA in #{pr_number}",
            "content": encoded,
            "branch": config.branch,
        }
        if sha is not None:
            payload["sha"] = sha
        try:
            client.request("PUT", put_path, payload)
            return doc
        except GitHubError as exc:
            if exc.status == 409 and attempt + 1 < MAX_PUT_RETRIES:
                continue
            raise

    raise RuntimeError("Exhausted retries updating CLA signature file")


def format_unsigned_comment(
    unsigned: list[Contributor],
    signed: list[Contributor],
    unlinked: list[str],
    config: Config,
) -> str:
    lines = [
        COMMENT_MARKER,
        "Thank you for your submission! We require all contributors to sign our "
        f"[Contributor License Agreement]({config.document_url}) before we can "
        "accept your contribution.",
        "",
    ]
    if unsigned:
        pending = ", ".join(f"@{c.login}" for c in unsigned)
        lines.append(f"**Pending signature:** {pending}")
    if signed:
        done = ", ".join(f"@{c.login}" for c in signed)
        lines.append(f"**Already signed:** {done}")
    if unlinked:
        missing = ", ".join(f"`{u}`" for u in unlinked)
        lines.append(
            f"**Unlinked commit author(s):** {missing} — please link the commit "
            "email to a GitHub account or amend the commit author."
        )
    if unsigned:
        lines.extend(
            [
                "",
                "To sign, please post a new comment on this pull request containing:",
                "",
                f"> {config.sign_phrase}",
                "",
                "To re-run the check after updating commits, comment `recheck`.",
            ]
        )
    return "\n".join(lines)


def format_signed_comment(signed: list[Contributor], config: Config) -> str:
    names = ", ".join(f"@{c.login}" for c in signed)
    detail = f" ({names})" if names else ""
    return "\n".join(
        [
            COMMENT_MARKER,
            f"All contributors{detail} have signed the "
            f"[Contributor License Agreement]({config.document_url}). Thank you!",
        ]
    )


def format_truncated_commits_comment(
    commit_count: int, config: Config
) -> str:
    return "\n".join(
        [
            COMMENT_MARKER,
            "Unable to verify "
            f"[Contributor License Agreement]({config.document_url}) "
            f"signatures: this pull request has {commit_count} commits, "
            f"exceeding GitHub's {MAX_PR_COMMITS_REST}-commit REST API limit.",
            "",
            f"Please squash or reduce this pull request to at most "
            f"{MAX_PR_COMMITS_REST} commits (or split it into smaller pull "
            "requests), then comment `recheck`.",
        ]
    )


def upsert_cla_comment(
    client: GitHubClient,
    config: Config,
    pr_number: int,
    body: str,
    *,
    comments: list[dict[str, Any]] | None = None,
    update_only: bool = False,
) -> None:
    """Create or update the single bot-owned marked CLA comment."""
    if comments is None:
        comments = client.get_paginated(
            f"/repos/{config.repository}/issues/{pr_number}/comments?per_page=100"
        )
    existing_id: int | None = None
    existing_body = ""
    for comment in comments:
        cuser = comment.get("user") or {}
        clogin = str(cuser.get("login") or "").lower()
        cbody = str(comment.get("body") or "")
        if clogin == "github-actions[bot]" and COMMENT_MARKER in cbody:
            existing_id = int(comment["id"])
            existing_body = cbody
            break

    if existing_id is not None:
        if existing_body != body:
            client.request(
                "PATCH",
                f"/repos/{config.repository}/issues/comments/{existing_id}",
                {"body": body},
            )
    elif not update_only:
        client.request(
            "POST",
            f"/repos/{config.repository}/issues/{pr_number}/comments",
            {"body": body},
        )


def set_commit_status(
    client: GitHubClient,
    config: Config,
    sha: str,
    state: str,
    description: str,
) -> None:
    client.request(
        "POST",
        f"/repos/{config.repository}/statuses/{sha}",
        {
            "state": state,
            "context": config.status_context,
            "description": description[:140],
            "target_url": config.document_url,
        },
    )


def _fetch_pr_and_commits(
    client: GitHubClient,
    config: Config,
    pr_number: int,
) -> tuple[dict[str, Any], list[dict[str, Any]], bool]:
    """Fetch PR metadata and commits, verifying head SHA did not change mid-fetch."""
    pr: dict[str, Any] = {}
    commits: list[dict[str, Any]] = []
    for _ in range(MAX_HEAD_FETCH_RETRIES):
        pr, _ = client.request("GET", f"/repos/{config.repository}/pulls/{pr_number}")
        if pr.get("state") != "open":
            return pr, [], True
        head_sha = str(pr["head"]["sha"])
        commits = client.get_paginated(
            f"/repos/{config.repository}/pulls/{pr_number}/commits?per_page=100"
        )
        pr_after, _ = client.request(
            "GET", f"/repos/{config.repository}/pulls/{pr_number}"
        )
        if pr_after.get("state") != "open":
            return pr_after, commits, True
        if str(pr_after["head"]["sha"]) == head_sha:
            if (
                is_commit_list_truncated(pr_after, commits)
                or not commits
                or str(commits[-1].get("sha") or "") == head_sha
            ):
                return pr_after, commits, True
        pr = pr_after
    return pr, commits, False


def is_commit_list_truncated(
    pr: dict[str, Any], commits: list[dict[str, Any]]
) -> bool:
    reported = pr.get("commits")
    if reported is not None:
        return int(reported) > len(commits)
    return len(commits) >= MAX_PR_COMMITS_REST


def _recover_signatures_from_comments(
    client: GitHubClient,
    config: Config,
    pr_number: int,
    repo_id: int,
    contributors: list[Contributor],
    signed_entries: list[dict[str, Any]],
    candidate_comments: list[dict[str, Any]],
) -> list[dict[str, Any]]:
    """Record signatures from eligible PR comments for any unsigned contributors."""
    by_id = {c.user_id: c for c in contributors}
    for item in candidate_comments:
        body = str(item.get("body") or "")
        if not comment_matches_sign_phrase(body, config.sign_phrase):
            continue
        cuser = item.get("user") or {}
        if not (cuser.get("login") and cuser.get("id")):
            continue
        uid = int(cuser["id"])
        signer = by_id.get(uid)
        if signer is None or has_signed(signer, signed_entries):
            continue
        sig_doc = record_signature(
            client=client,
            config=config,
            contributor=Contributor(login=str(cuser["login"]), user_id=uid),
            comment_id=int(item["id"]),
            repo_id=repo_id,
            pr_number=pr_number,
            now_iso=item.get("created_at"),
        )
        signed_entries = sig_doc["signedContributors"]
        print(f"Recorded CLA signature for @{cuser['login']}.")
    return signed_entries


def run_check(config: Config, client: GitHubClient, event: dict[str, Any]) -> int:
    """Execute the CLA workflow check. Returns process exit code (0=pass, 1=fail)."""
    if config.event_name in ("pull_request", "pull_request_target"):
        pr_payload = event.get("pull_request") or {}
        pr_number = int(pr_payload["number"])
        comment = None
    elif config.event_name == "issue_comment":
        issue = event.get("issue") or {}
        if not issue.get("pull_request"):
            print("Ignoring issue_comment on non-PR issue.")
            return 0
        pr_number = int(issue["number"])
        comment = event.get("comment") or {}
        comment_body = str(comment.get("body") or "")
        commenter_login = str((comment.get("user") or {}).get("login") or "")
        if is_allowlisted(commenter_login, config.allowlist):
            if not comment_is_recheck(comment_body):
                print(
                    "Ignoring non-recheck comment from allowlisted user "
                    f"{commenter_login}."
                )
                return 0
        elif not (
            comment_matches_sign_phrase(comment_body, config.sign_phrase)
            or comment_is_recheck(comment_body)
        ):
            print("Ignoring comment without CLA sign phrase or recheck command.")
            return 0
    else:
        print(f"Unsupported event: {config.event_name}", file=sys.stderr)
        return 1

    pr, commits, head_stable = _fetch_pr_and_commits(client, config, pr_number)
    if pr.get("state") != "open":
        print(f"Ignoring PR #{pr_number} with state '{pr.get('state')}'.")
        return 0
    if not head_stable:
        print(
            f"PR #{pr_number} head SHA changed repeatedly during fetch; "
            "skipping stale status write."
        )
        return 0

    head_sha = str(pr["head"]["sha"])
    repo_id = int(pr["base"]["repo"]["id"])

    if is_commit_list_truncated(pr, commits):
        reported = int(pr.get("commits") or len(commits))
        set_commit_status(
            client,
            config,
            head_sha,
            "failure",
            f"PR exceeds {MAX_PR_COMMITS_REST}-commit REST API limit.",
        )
        upsert_cla_comment(
            client,
            config,
            pr_number,
            format_truncated_commits_comment(reported, config),
        )
        print(
            f"CLA check failed: PR #{pr_number} has {reported} commits "
            f"(>{MAX_PR_COMMITS_REST} REST API limit).",
            file=sys.stderr,
        )
        return 1

    contributors, unlinked = collect_pr_contributors(pr, commits, config.allowlist)
    sig_doc, _ = load_signatures(client, config)
    signed_entries = sig_doc["signedContributors"]

    pr_comments = client.get_paginated(
        f"/repos/{config.repository}/issues/{pr_number}/comments?per_page=100"
    )
    if any(not has_signed(c, signed_entries) for c in contributors):
        candidate_comments = list(pr_comments)
        if comment is not None:
            existing_ids = {int(c["id"]) for c in candidate_comments if "id" in c}
            if int(comment.get("id", -1)) not in existing_ids:
                candidate_comments.append(comment)
        signed_entries = _recover_signatures_from_comments(
            client=client,
            config=config,
            pr_number=pr_number,
            repo_id=repo_id,
            contributors=contributors,
            signed_entries=signed_entries,
            candidate_comments=candidate_comments,
        )

    signed = [c for c in contributors if has_signed(c, signed_entries)]
    unsigned = [c for c in contributors if not has_signed(c, signed_entries)]

    if not unsigned and not unlinked:
        set_commit_status(
            client,
            config,
            head_sha,
            "success",
            "All contributors have signed the CLA.",
        )
        upsert_cla_comment(
            client,
            config,
            pr_number,
            format_signed_comment(signed, config),
            comments=pr_comments,
            update_only=True,
        )
        print("CLA check passed.")
        return 0

    set_commit_status(
        client,
        config,
        head_sha,
        "failure",
        "Waiting for contributor(s) to sign the CLA.",
    )
    upsert_cla_comment(
        client,
        config,
        pr_number,
        format_unsigned_comment(unsigned, signed, unlinked, config),
        comments=pr_comments,
    )
    pending_names = [f"@{c.login}" for c in unsigned] + unlinked
    print(f"CLA check failed; pending: {', '.join(pending_names)}", file=sys.stderr)
    return 1


def main() -> int:
    config = Config.from_env()
    with open(config.event_path, encoding="utf-8") as fh:
        event = json.load(fh)
    client = GitHubClient(token=config.token, api_url=config.api_url)
    return run_check(config, client, event)


if __name__ == "__main__":
    raise SystemExit(main())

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
