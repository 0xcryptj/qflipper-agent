"""Starts an installed copy the way an AI app does and expects sensible answers: smoke_test.py <program>"""
import json
import os
import subprocess
import sys
import threading

bridge = subprocess.Popen([sys.argv[1], "mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
threading.Timer(100, lambda: (print("failed: no answer in time", flush=True), os._exit(1))).start()


def ask(number, method, params):
    print(json.dumps({"jsonrpc": "2.0", "id": number, "method": method, "params": params}), file=bridge.stdin, flush=True)
    return json.loads(bridge.stdout.readline())["result"]


def test():
    assert ask(1, "initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "smoke", "version": "1"}})["serverInfo"]
    names = [tool["name"] for tool in ask(2, "tools/list", {})["tools"]]
    assert "get_device_info" in names, names

    # Only the app itself knows this, so it has to open
    answer = ask(3, "tools/call", {"name": "get_device_info", "arguments": {}})["content"][0]["text"]
    assert "no Flipper is connected" in answer or "firmware" in answer, answer
    print("ok,", len(names), "tools,", answer[:60])


try:
    test()
except BaseException as error:
    print("failed:", repr(error))
    sys.stdout.flush()
    os._exit(1)

bridge.stdin.close()
sys.stdout.flush()
os._exit(0)
