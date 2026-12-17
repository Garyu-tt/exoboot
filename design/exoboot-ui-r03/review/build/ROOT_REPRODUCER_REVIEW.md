# Root review of the published reproduction helper

Source-only PASS, 2026-12-17. Reviewed `reproduce.py` SHA-256 `68acf88eb8d5d6826973eb3cf86a29d3a91c314b5070cd18e30dbff9892c8864`. The root reviewer read the complete helper and independently re-read the final dependency-lock pin and exact output-count guards.

It resolves the repository correctly from its public location, verifies both pinned R20 gates and source/review hashes, copies only the declared inputs into new directories, and invokes the same existing build recipes. It verifies the unchanged dependency lock and distribution archives, uses bounded child process groups, records two clean attempts, checks the known main executable hash and requires matching output sets (2 Connect / 8 Companion). It does not download/install SDKs, execute Windows apps or access a console. The Connect recipe intentionally retains its mirbi-linux host guard.

No further builds were run to review this convenience helper. The actual two-build evidence comes from the previously executed isolated wrappers and original build recipes, which are separately preserved. This source review is not a new build result.

Task-owned Linux paths in raw build logs identify the isolated build locations. They are retained as provenance. Private Windows profile/desktop receipts and credentials are not part of this public build package.
