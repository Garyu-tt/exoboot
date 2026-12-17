# R03 MEAPI Web CI — narrow workflow source review

Verdict: **PASS_SOURCE_REVIEW**. This note reviews the workflow delta only; it
does not claim a new GitHub Actions run, firmware build, or device test.

Reviewed file: `.github/workflows/exoboot-meapi-web.yml`, SHA-256
`d72009e3199fb43b54f96221aff87aa52cd19249a24a178778c61f0aac2b3800`.
The comparison base is the published PR277 tree
`f02bb8a61d99320a084a8dba1ee5c11a489d2be9`.

The change adds `tests/exoboot_interface*.cjs` to both existing push and
pull-request path filters. It therefore schedules this workflow when the new
interface/theme Node fixture changes, even without a simultaneous product edit.
Existing `tools/exoboot/**`, `tests/test_meapi*.py`, Web fixture, and workflow-self
triggers remain intact. The three new Python modules match the existing Python
test pattern and need no additional discovery path.

The existing Node step now names both test files explicitly:

```sh
node --test tests/exoboot_web_console.test.cjs tests/exoboot_interface_theme.test.cjs
```

The existing console fixture is retained. The added fixture uses in-memory
contexts and fake fetch/stream responses; it does not launch a browser, USB owner,
production gateway, or external network service.

Read-only `contents` permissions, Ubuntu runner, checkout, Python 3.12, Node 22,
the existing optional Web dependency installation, and both existing Python
discovery steps are unchanged. No secrets, privileged runner settings, compiler,
firmware workflow, upload/deploy action, or hardware endpoint was added.

The separate real-Chromium harness is **not** run by this workflow. Its synthetic
renderer result is archived independently in `browser/result.json`. Changes
only to that harness are outside the newly added Node-fixture path filter; this
review does not present the Node job as browser or physical acceptance.
