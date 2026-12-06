"""Proves that surr_common.py builds the same request as surr.

Starts a fake OpenAI-style server, runs the real `surr-probe-llm --eval`
against it (ollama profile) and compares, case by case, the system and user
messages received with the ones surr_common.py builds.

    python3 -I tools/finetune/check_prompts.py [conjunto.json ...]

Exits 0 if all requests are identical, 1 if any differs.
"""
import http.server
import json
import pathlib
import subprocess
import sys
import threading

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import surr_common as sc  # noqa: E402

received = []


class FakeServer(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        received.append(body["messages"])
        user = body["messages"][-1]["content"]
        # Echo the speech itself, so the probe moves on without waiting.
        text = user.split("\n", 1)[1].rsplit("\n", 1)[0] or "x"
        reply = {"choices": [{"message": {"role": "assistant", "content": text}, "finish_reason": "stop"}]}
        data = json.dumps(reply).encode()
        self.send_response(200)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def log_message(self, *a):
        pass


def main():
    sets = sys.argv[1:] or [str(sc.ROOT / "tools/eval" / n) for n in
                            ("dictation.json", "post-processing.json", "dictation-dev.json", "dictation-test.json")]
    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), FakeServer)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    base = "http://127.0.0.1:%d/v1" % srv.server_address[1]
    table = sc.prompts()
    errors = total = 0
    for eval_set in sets:
        if not pathlib.Path(eval_set).exists():
            print("skipped (does not exist):", eval_set)
            continue
        received.clear()
        subprocess.run([str(sc.ROOT / "build-dev/bin/surr-probe-llm"), "--provider", "ollama", "--base", base,
                        "--model", "fake", "--eval", eval_set, "--timeout", "30"],
                       check=True, capture_output=True, env={"PATH": "/usr/bin:/bin", "HOME": "/nonexistent",
                                                             "DBUS_SESSION_BUS_ADDRESS": "unix:path=/nonexistent"})
        cases = sc.load_cases(eval_set)
        if len(received) != len(cases):
            print("%s: %d requests for %d cases" % (eval_set, len(received), len(cases)))
            errors += 1
            continue
        for case, msgs in zip(cases, received):
            total += 1
            expected = sc.case_messages(case, table)
            if [m["content"] for m in msgs] != [m["content"] for m in expected]:
                errors += 1
                print("DIFFERENT:", pathlib.Path(eval_set).name, case["id"])
    srv.shutdown()
    print("%d requests checked, %d different" % (total, errors))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
