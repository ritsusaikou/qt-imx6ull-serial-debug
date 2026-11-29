# -*- coding: utf-8 -*-
"""本地模拟板端代理，用于在没有开发板时联调上位机界面。"""
import socket
import threading
import time

state = {"led": 0, "beep": 0, "key": 0, "touch": "0,0"}


def status():
    return "STATUS LED=%d BEEP=%d KEY=%d TOUCH=%s" % (
        state["led"], state["beep"], state["key"], state["touch"])


def handle(line, conn):
    text = line.strip()
    if not text:
        return None
    up = text.upper()
    if up == "PING":
        return "PONG"
    if up == "VER":
        return "VER BoardAgent 1.0 (mock)"
    if up == "STATUS":
        return status()
    if up.startswith("LED"):
        arg = up[4:].strip()
        if arg == "ON":
            state["led"] = 1
        elif arg == "OFF":
            state["led"] = 0
        elif arg == "TOGGLE":
            state["led"] = 0 if state["led"] else 1
        elif arg.startswith("BLINK"):
            return "OK BLINK=400"
        return "OK LED=%d" % state["led"]
    if up.startswith("BEEP"):
        arg = up[4:].strip()
        if arg in ("", "ON"):
            state["beep"] = 1
            return "OK BEEP=1"
        if arg == "OFF":
            state["beep"] = 0
            return "OK BEEP=0"
        state["beep"] = 1
        threading.Timer(0.4, lambda: state.update(beep=0)).start()
        return "OK BEEP=%s" % arg
    if up == "KEY?":
        return "KEY=%d" % state["key"]
    if up.startswith("ECHO"):
        return text
    return "ERR UNKNOWN_CMD"


def client(conn, addr):
    print("client", addr)
    conn.sendall(b"READY BoardAgent 1.0\n")

    def events():
        time.sleep(1.2)
        try:
            conn.sendall(b"STATUS LED=1 BEEP=0 KEY=0 TOUCH=412,268\n")
        except Exception:
            pass
        time.sleep(2.8)
        try:
            state["key"] = 1
            conn.sendall(b"EVT KEY DOWN 28\n")
            time.sleep(0.8)
            state["key"] = 0
            conn.sendall(b"EVT KEY UP 28\n")
            time.sleep(1.0)
            conn.sendall(b"EVT TOUCH DOWN 412 268\n")
            state["touch"] = "412,268"
            time.sleep(0.6)
            conn.sendall(b"EVT TOUCH MOVE 468 291\n")
            state["touch"] = "468,291"
            time.sleep(0.6)
            conn.sendall(b"EVT TOUCH UP 468 291\n")
        except Exception:
            pass

    threading.Thread(target=events, daemon=True).start()

    buf = b""
    try:
        while True:
            data = conn.recv(1024)
            if not data:
                break
            buf += data
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                reply = handle(line.decode("utf-8", "ignore").rstrip("\r"), conn)
                if reply:
                    conn.sendall((reply + "\n").encode())
    except Exception:
        pass
    finally:
        conn.close()


srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", 8888))
srv.listen(5)
print("mock board agent on 127.0.0.1:8888")
while True:
    c, a = srv.accept()
    threading.Thread(target=client, args=(c, a), daemon=True).start()
