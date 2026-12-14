# SPDX-License-Identifier: GPL-2.0-only
"""Local Python dependencies must trigger native Profile15 qualification."""
import ast
import fnmatch
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
WORKFLOW = ROOT / ".github/workflows/exoboot-profile15-native.yml"
TESTS = ROOT / "tests"
SEARCH = (ROOT / "tools/exoboot", TESTS, ROOT / "tools")


def local_import_closure(paths):
    pending = list(paths)
    seen = set()
    while pending:
        path = pending.pop()
        if path in seen:
            continue
        seen.add(path)
        for node in ast.walk(ast.parse(path.read_text(encoding="utf-8"))):
            if isinstance(node, ast.Import):
                names = (entry.name for entry in node.names)
            elif isinstance(node, ast.ImportFrom) and node.module:
                names = (node.module,)
            else:
                continue
            for name in names:
                relative = name.replace(".", "/") + ".py"
                for directory in SEARCH:
                    candidate = directory / relative
                    if candidate.is_file():
                        pending.append(candidate)
                        break
    return seen


class Profile15WorkflowInputs(unittest.TestCase):
    def test_host_python_imports_trigger_push_and_pull_request(self):
        host_tests = set(TESTS.glob("test_linux_direct14*.py"))
        host_tests.update(TESTS.glob("test_meapi_linux_direct14*.py"))
        host_tests.add(TESTS / "test_meapi_http.py")
        dependencies = local_import_closure(host_tests)
        triggers = WORKFLOW.read_text(encoding="utf-8").split("\npermissions:", 1)[0]
        sections = dict(zip(("push", "pull_request"),
                            re.split(r"\n  (?:push|pull_request):", triggers)[1:],
                            strict=True))
        for event, section in sections.items():
            patterns = re.findall(r"^      - '([^']+)'$", section, re.M)
            for path in sorted(dependencies):
                relative = path.relative_to(ROOT).as_posix()
                with self.subTest(event=event, path=relative):
                    self.assertTrue(any(fnmatch.fnmatchcase(relative, p) for p in patterns))
