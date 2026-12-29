#!/usr/bin/env python3
"""
Checks that req-res-log-validator.py names the failing command in the job log.
Needs the packages in requirements.txt. Run it directly.
"""
import os
import subprocess
import sys
import tempfile
import unittest

VALIDATOR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "req-res-log-validator.py")

LOAD = """
import functools, importlib.util, multiprocessing, os, sys
spec = importlib.util.spec_from_file_location("validator", sys.argv[1])
validator = sys.modules["validator"] = importlib.util.module_from_spec(spec)
spec.loader.exec_module(validator)
# Many lines when printed, so a report that puts the schema before the command fails.
docs = {"get": {"reply_schema": {"oneOf": [{"type": "string", "description": str(i)} for i in range(20)]}}}
"""

# What the script's main does.
POOL = LOAD + """
with multiprocessing.get_context("fork").Pool(1) as pool:
    pool.map(functools.partial(validator.process_file, docs), [sys.argv[2]])
"""

# A pool worker that is terminated never flushes its stdout.
KILLED_WORKER = LOAD + """
try:
    validator.process_file(docs, sys.argv[2])
except Exception:
    os._exit(0)
"""

GET = b"3\r\nget\r\n5\r\nord:k\r\n12\r\n__argv_end__\r\n"
BAD_REPLY = b"*2\r\n+invalidate\r\n*1\r\n$5\r\nord:k\r\n"


class TestFailureReport(unittest.TestCase):
    def run_validator(self, code, content):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "stdout.reqres")
            with open(path, "wb") as f:
                f.write(content)
            result = subprocess.run([sys.executable, "-c", code, VALIDATOR, path],
                                    env={**os.environ, "PYTHONUNBUFFERED": ""},
                                    stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        return path, result

    def report(self, path):
        return (f"JSON schema validation error on {path}: "
                "['invalidate', ['ord:k']] is not valid under any of the given schemas\n"
                "argv: ['get', 'ord:k']\n"
                'Response: ["invalidate", ["ord:k"]]\n')

    def test_schema_error_raised_by_the_pool_names_the_command(self):
        path, result = self.run_validator(POOL, GET + BAD_REPLY)
        self.assertIn("RuntimeError: " + self.report(path), result.stderr)

    def test_schema_error_report_survives_a_killed_worker(self):
        path, result = self.run_validator(KILLED_WORKER, GET + BAD_REPLY)
        self.assertIn(self.report(path), result.stdout)

    def test_parse_error_location_survives_a_killed_worker(self):
        path, result = self.run_validator(KILLED_WORKER, GET + b":not-a-number\r\n")
        self.assertIn(f"General error while processing {path}:7: ", result.stdout)


if __name__ == "__main__":
    unittest.main()
