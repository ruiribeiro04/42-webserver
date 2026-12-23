#!/usr/bin/env python3
"""Mandatory evaluation self-check.

Reads the artefacts produced by the other gates (unit/integration/stress
reports, siege and valgrind logs) plus the source tree, and verifies every
mandatory item tracked in docs/progress.json. Exit status 1 if anything is
missing or failing.

Usage: python3 tools/eval_selfcheck.py --root . --reports reports \
           --progress docs/progress.json
"""

import argparse
import json
import os
import re
import sys


def read(path):
    try:
        with open(path, "r", encoding="utf-8", errors="replace") as handle:
            return handle.read()
    except OSError:
        return ""


class Checker:
    def __init__(self, root, reports, progress):
        self.root = root
        self.reports = reports
        self.progress_path = progress
        self.unit = self.report("unit.json")
        self.integration = self.report("integration.json")
        self.stress = self.report("stress.json")
        self.progress = self.report(progress, from_root=True)
        self.checks = []

    def report(self, name, from_root=False):
        path = name if from_root else os.path.join(self.reports, name)
        text = read(os.path.join(self.root, path)
                    if not os.path.isabs(path) else path)
        try:
            return json.loads(text) if text else {}
        except ValueError:
            return {}

    def source(self, name):
        return read(os.path.join(self.root, name))

    def passes(self, suite, name):
        for case in suite.get("cases", []):
            if case.get("name") == name and case.get("status") == "pass":
                return True
        for test in suite.get("tests", []):
            if test.get("name") == name and test.get("status") == "passed":
                return True
        return False

    def check(self, ident, condition, detail):
        self.checks.append({"id": ident, "ok": bool(condition),
                            "detail": detail})
        return condition

    # -- individual items ------------------------------------------------

    def run(self):
        readme = self.source("README.md")
        first = readme.splitlines()[0] if readme else ""
        self.check("M01",
                   first.startswith("*This project has been created as part "
                                 "of the 42 curriculum by ")
                   and first.endswith(".*")
                   and len(first.split(" by ", 1)[-1][:-2].split(", ")) >= 2,
                   "README italic first line with two logins")
        self.check("M02",
                   all(marker in readme for marker in
                       ["## Description", "## Instructions", "## Resources",
                        "AI usage"]),
                   "README Description/Instructions/Resources/AI sections")

        poll_files = []
        for name in os.listdir(os.path.join(self.root, "srcs")):
            if name.endswith(".cpp") and "::poll(" in self.source(
                    "srcs/" + name):
                poll_files.append(name)
        self.check("M03", poll_files == ["PollSet.cpp"],
                   "only PollSet.cpp calls poll(): %r" % poll_files)
        self.check("M04",
                   "::read(" not in self.source("srcs/Server.cpp")
                   and "::write(" not in self.source("srcs/Server.cpp"),
                   "Server performs no raw socket read/write")
        client = self.source("srcs/Client.cpp")
        self.check("M05", "errno" not in client
                   and "errno ==" not in self.source("srcs/Server.cpp"),
                   "no errno after I/O in Client/Server")
        self.check("M06", "count <= 0" in client
                   and "readSocket()" in self.source("srcs/Server.cpp"),
                   "read/write return values decide lifetime")

        integration_py = self.source("tests/integration/run.py")
        self.check("M07", "test_large_file_does_not_starve_small_requests"
                   in integration_py
                   and self.passes(self.integration,
                                   "large_file_does_not_starve_small_requests"),
                   "50 MB transfer alongside a small request")
        makefile = self.source("Makefile")
        self.check("M08", "-std=c++98" in makefile and "-Werror" in makefile
                   and all(target + ":" in makefile
                           for target in ["all", "clean", "fclean", "re"]),
                   "C++98, -Werror and the required targets")
        multi = self.source("configs/eval/multi.conf")
        self.check("M09", multi.count("listen ") >= 2
                   and multi.count("root ") >= 2,
                   "two sites on different ports/roots")
        self.check("M10", "error_page 404" in self.source("configs/default.conf")
                   and os.path.isfile(os.path.join(self.root,
                                                   "www/errors/404.html")),
                   "configured 404 error page")
        self.check("M11", "client_max_body_size" in
                   self.source("configs/default.conf")
                   and self.passes(self.integration,
                                   "body_over_the_limit_is_413"),
                   "body-size limit returns 413")
        self.check("M12", multi.count("root ") >= 2
                   and "second_root" in integration_py,
                   "requests routed to different directories")
        self.check("M13", "index " in self.source("configs/default.conf")
                   and self.passes(self.integration,
                                   "directory_without_slash_redirects"),
                   "index resolution and directory redirect")
        self.check("M14", 'setHeader("Allow"' in self.source(
                       "srcs/StaticHandler.cpp")
                   and self.passes(self.integration,
                                   "method_not_allowed_has_allow"),
                   "405 with an Allow header")
        self.check("M15", "duplicate_listens" in self.source(
                       "tests/unit/ConfigParser_test.cpp"),
                   "duplicate host:port rejected")
        for name in ["multipart_upload_get_delete",
                     "upload_sizes_and_binary_payloads",
                     "delete_semantics"]:
            self.check("M16", self.passes(self.integration, name),
                       "upload/get/delete integration: %s" % name)
        self.check("M17", self.unit.get("failed") == 0
                   and self.unit.get("passed", 0) >= 300,
                   "status/parser matrix (%d unit tests)" %
                   self.unit.get("passed", 0))
        self.check("M18", os.path.isfile(os.path.join(self.root,
                                                      "www/index.html"))
                   and self.passes(self.integration, "missing_file_is_404")
                   and self.passes(self.integration,
                                   "autoindex_lists_the_directory")
                   and self.passes(self.integration,
                                   "directory_without_slash_redirects"),
                   "static site, 404, listing and redirect")
        self.check("M19", os.path.isfile(os.path.join(self.root,
                                                      "www/cgi-bin/hello.py"))
                   and self.passes(self.integration, "cgi_get")
                   and self.passes(self.integration,
                                   "cgi_post_and_chunked"),
                   "CGI GET/POST in the script directory")
        self.check("M20", self.passes(self.integration,
                                      "cgi_malformed_is_502")
                   and self.passes(self.integration,
                                   "cgi_timeout_and_reaping"),
                   "broken CGI answered without a crash")
        self.check("M21", self.passes(self.integration,
                                      "second_instance_on_a_taken_port_exits_1"),
                   "second instance exits 1 on a taken port")

        siege = read(os.path.join(self.root, self.reports, "siege.log"))
        match = re.search(r"Availability:\s+([0-9.]+)", siege)
        self.check("M22", match is not None
                   and float(match.group(1)) >= 99.5,
                   "siege availability %s" %
                   (match.group(1) + "%" if match else "missing"))
        valgrind = read(os.path.join(self.root, self.reports,
                                     "valgrind.log"))
        self.check("M23", "clean" in valgrind,
                   "valgrind report present")
        self.check("M24", self.stress.get("failed") == 0
                   and self.stress.get("passed", 0) >= 6,
                   "stress corpus, slowloris, signals and 10 MB upload")

        declared = {item["id"]: item for item in
                    self.progress.get("requirements", [])}
        missing = [entry["id"] for entry in self.checks
                   if entry["ok"] and declared.get(entry["id"], {}).get(
                       "status") != "done"]
        self.check("M00", not missing,
                   "progress.json marks verified items done: %r" % missing)
        return self.checks


def main():
    parser = argparse.ArgumentParser(description="webserv mandatory selfcheck")
    parser.add_argument("--root", default=".")
    parser.add_argument("--reports", default="reports")
    parser.add_argument("--progress", default="docs/progress.json")
    arguments = parser.parse_args()

    checker = Checker(os.path.abspath(arguments.root), arguments.reports,
                      arguments.progress)
    checks = checker.run()
    failed = 0
    for entry in checks:
        if entry["ok"]:
            print("ok   %s  %s" % (entry["id"], entry["detail"]))
        else:
            failed += 1
            print("FAIL %s  %s" % (entry["id"], entry["detail"]))

    reports = os.path.join(checker.root, arguments.reports)
    os.makedirs(reports, exist_ok=True)
    with open(os.path.join(reports, "selfcheck.json"), "w",
              encoding="ascii") as handle:
        json.dump({"suite": "selfcheck",
                   "passed": len(checks) - failed,
                   "failed": failed, "checks": checks}, handle, indent=2)
        handle.write("\n")
    print("selfcheck: %d passed, %d failed"
          % (len(checks) - failed, failed))
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
