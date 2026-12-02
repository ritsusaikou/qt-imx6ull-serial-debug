#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
board_agent.py - i.MX6ULL 开发板端指令代理

功能：
  1. 通过 TCP(8888) 或标准输入（串口控制台）接收上位机 ASCII 指令
  2. 控制 sys-led / beep 两个 LED 设备
  3. 读取 gpio_keys 按键与 goodix 触摸屏事件并主动上报
  4. 兼容 Python 3.5（正点原子 i.MX6ULL 出厂镜像）

用法：
  python3 board_agent.py --stdio --tcp 8888        # 串口控制台交互 + 网络同时监听
  python3 board_agent.py --tcp 8888 --daemon       # 后台常驻，仅网络
  python3 board_agent.py --stdio                   # 仅串口控制台
"""

import os
import sys
import time
import socket
import struct
import threading
import argparse
import signal
import subprocess

VERSION = "BoardAgent 1.0"

LED_DIR = "/sys/class/leds/sys-led"
BEEP_DIR = "/sys/class/leds/beep"
KEY_DEV = "/dev/input/event2"
TOUCH_DEV = "/dev/input/event1"

EV_SYN = 0
EV_KEY = 1
EV_ABS = 3
ABS_X = 0x00
ABS_Y = 0x01
ABS_MT_POSITION_X = 0x35
ABS_MT_POSITION_Y = 0x36

state_lock = threading.Lock()
state = {"led": 0, "beep": 0, "key": 0, "touch": "0,0", "touch_down": False}
clients = []
udp_clients = set()
udp_lock = threading.Lock()
clients_lock = threading.Lock()
blink_stop = threading.Event()
blink_thread = None
verbose = True


# ------------------------------------------------------------------ 硬件
def _write(path, value):
    try:
        with open(path, "w") as f:
            f.write(str(value))
        return True
    except Exception as exc:
        log("write %s failed: %s" % (path, exc))
        return False


def led_set(on):
    _write(os.path.join(LED_DIR, "trigger"), "none")
    ok = _write(os.path.join(LED_DIR, "brightness"), 1 if on else 0)
    with state_lock:
        state["led"] = 1 if on else 0
    return ok


_HERE = os.path.dirname(os.path.abspath(__file__))
BEEP_BIN = os.path.join(_HERE, "beepd")
if not os.path.exists(BEEP_BIN):
    BEEP_BIN = "/root/beepd"
BEEP_FREQ = 2700
_beep_proc = None
_beep_lock = threading.Lock()


def _reap(proc):
    """回收子进程，避免产生僵尸进程"""
    try:
        proc.wait()
    except Exception:
        pass


def beep_stop():
    """停止鸣响：结束方波进程并把 GPIO 拉回静音电平"""
    global _beep_proc
    with _beep_lock:
        proc = _beep_proc
        _beep_proc = None
    if proc is not None:
        if proc.poll() is None:
            try:
                proc.terminate()
            except Exception:
                pass
        try:
            proc.wait(timeout=1)
        except Exception:
            pass
    _write(os.path.join(BEEP_DIR, "brightness"), 0)
    with state_lock:
        state["beep"] = 0


def beep_start():
    """持续鸣响：板载为无源蜂鸣器，必须用方波驱动"""
    global _beep_proc
    beep_stop()
    if os.path.exists(BEEP_BIN):
        try:
            with _beep_lock:
                _beep_proc = subprocess.Popen([BEEP_BIN, str(BEEP_FREQ), "0"])
            with state_lock:
                state["beep"] = 1
            return True
        except Exception as exc:
            log("beepd start failed: %s" % exc)
    # 退路：有源蜂鸣器可直接给高电平
    _write(os.path.join(BEEP_DIR, "brightness"), 255)
    with state_lock:
        state["beep"] = 1
    return True


def _clear_beep_flag():
    with state_lock:
        state["beep"] = 0


def beep_once(ms):
    """鸣响固定时长"""
    ms = max(1, int(ms))
    if os.path.exists(BEEP_BIN):
        try:
            proc = subprocess.Popen([BEEP_BIN, str(BEEP_FREQ), str(ms)])
            reaper = threading.Thread(target=_reap, args=(proc,))
            reaper.daemon = True
            reaper.start()
            with state_lock:
                state["beep"] = 1
            timer = threading.Timer(ms / 1000.0 + 0.05, _clear_beep_flag)
            timer.daemon = True
            timer.start()
            return True
        except Exception as exc:
            log("beepd run failed: %s" % exc)

    def worker():
        _write(os.path.join(BEEP_DIR, "brightness"), 255)
        with state_lock:
            state["beep"] = 1
        time.sleep(ms / 1000.0)
        _write(os.path.join(BEEP_DIR, "brightness"), 0)
        _clear_beep_flag()

    t = threading.Thread(target=worker)
    t.daemon = True
    t.start()
    return True


def led_blink(period_ms):
    global blink_thread
    blink_stop.set()
    if blink_thread is not None:
        blink_thread.join(1.0)
        blink_thread = None
    blink_stop.clear()
    if period_ms <= 0:
        return

    def worker():
        on = False
        while not blink_stop.is_set():
            on = not on
            led_set(on)
            if blink_stop.wait(max(50, period_ms) / 1000.0):
                break
        led_set(False)

    blink_thread = threading.Thread(target=worker)
    blink_thread.daemon = True
    blink_thread.start()


def status_line():
    with state_lock:
        return "STATUS LED=%d BEEP=%d KEY=%d TOUCH=%s" % (
            state["led"], state["beep"], state["key"], state["touch"])


# ------------------------------------------------------------------ 输出
def log(text):
    if verbose:
        sys.stderr.write("[agent] %s\n" % text)
        sys.stderr.flush()


def broadcast(text):
    data = (text + "\n").encode("utf-8")
    with udp_lock:
        for addr in list(udp_clients):
            try:
                _udp_sock.sendto(data, addr)
            except Exception:
                udp_clients.discard(addr)
    with clients_lock:
        for conn in list(clients):
            try:
                conn.sendall(data)
            except Exception:
                try:
                    clients.remove(conn)
                except ValueError:
                    pass
                try:
                    conn.close()
                except Exception:
                    pass
    if sys.stdout is not None:
        try:
            sys.stdout.write(text + "\n")
            sys.stdout.flush()
        except Exception:
            pass


# ------------------------------------------------------------------ 指令
def handle_command(line):
    """返回回复字符串；返回 None 表示无需回复"""
    text = line.strip()
    if not text:
        return None

    upper = text.upper()

    if upper == "PING":
        return "PONG"
    if upper == "VER":
        return "VER " + VERSION
    if upper == "STATUS":
        return status_line()
    if upper in ("HELP", "?"):
        return ("OK HELP: PING VER STATUS LED ON|OFF|TOGGLE|BLINK ms "
                "BEEP ON|OFF|ms KEY? ECHO text")

    if upper.startswith("LED "):
        arg = text[4:].strip().upper()
        if arg == "ON":
            led_set(True)
            return "OK LED=1"
        if arg == "OFF":
            led_blink(0)
            led_set(False)
            return "OK LED=0"
        if arg == "TOGGLE":
            with state_lock:
                target = 0 if state["led"] else 1
            led_set(target == 1)
            return "OK LED=%d" % target
        if arg.startswith("BLINK"):
            parts = arg.split()
            ms = 500
            if len(parts) > 1:
                try:
                    ms = int(parts[1])
                except ValueError:
                    return "ERR BAD_PARAM"
            if ms == 0:
                led_blink(0)
                led_set(False)
                return "OK BLINK=0"
            led_blink(ms)
            return "OK BLINK=%d" % ms
        return "ERR BAD_LED_CMD"

    if upper.startswith("BEEP"):
        arg = text[4:].strip().upper()
        if arg in ("", "ON"):
            beep_start()
            return "OK BEEP=1"
        if arg == "OFF":
            beep_stop()
            return "OK BEEP=0"
        if arg.startswith("FREQ"):
            global BEEP_FREQ
            parts = arg.split()
            if len(parts) > 1:
                try:
                    hz = int(parts[1])
                except ValueError:
                    return "ERR BAD_PARAM"
                if 100 <= hz <= 8000:
                    BEEP_FREQ = hz
                    return "OK FREQ=%d" % BEEP_FREQ
            return "ERR BAD_PARAM"
        try:
            ms = int(arg)
        except ValueError:
            return "ERR BAD_PARAM"
        beep_once(ms)
        return "OK BEEP=%d" % ms

    if upper == "KEY?":
        with state_lock:
            return "KEY=%d" % state["key"]

    if upper.startswith("ECHO "):
        return text

    return "ERR UNKNOWN_CMD"


def process_line(line):
    reply = handle_command(line)
    if reply is not None:
        broadcast(reply)


# ------------------------------------------------------------------ 输入设备
def input_loop(path, is_touch):
    try:
        dev = open(path, "rb")
    except Exception as exc:
        log("open %s failed: %s" % (path, exc))
        return

    fmt = "llHHi"
    size = struct.calcsize(fmt)
    log("watching %s (%d bytes/event)" % (path, size))

    x = 0
    y = 0
    have_pos = False

    while True:
        try:
            data = dev.read(size)
        except Exception:
            break
        if not data or len(data) < size:
            time.sleep(0.1)
            continue

        _, _, ev_type, code, value = struct.unpack(fmt, data)

        if is_touch:
            if ev_type == EV_KEY and code == 0x14A:          # BTN_TOUCH
                with state_lock:
                    state["touch_down"] = bool(value)
                if value:
                    broadcast("EVT TOUCH DOWN %d %d" % (x, y))
                else:
                    broadcast("EVT TOUCH UP %d %d" % (x, y))
            elif ev_type == EV_ABS:
                if code == 0x39:                              # ABS_MT_TRACKING_ID
                    if value == -1:
                        with state_lock:
                            state["touch_down"] = False
                        broadcast("EVT TOUCH UP %d %d" % (x, y))
                    else:
                        with state_lock:
                            state["touch_down"] = True
                        broadcast("EVT TOUCH DOWN %d %d" % (x, y))
                elif code in (ABS_MT_POSITION_X, ABS_X):
                    x = value
                    have_pos = True
                elif code in (ABS_MT_POSITION_Y, ABS_Y):
                    y = value
                    have_pos = True
            elif ev_type == EV_SYN and have_pos:
                with state_lock:
                    down = state["touch_down"]
                    state["touch"] = "%d,%d" % (x, y)
                if down:
                    broadcast("EVT TOUCH MOVE %d %d" % (x, y))
                have_pos = False
        else:
            if ev_type == EV_KEY:
                with state_lock:
                    state["key"] = 1 if value else 0
                broadcast("EVT KEY %s %d" % ("DOWN" if value else "UP", code))
                if value:
                    # 板载按键同时翻转 LED，便于观察本地响应
                    with state_lock:
                        target = 0 if state["led"] else 1
                    led_set(target == 1)
                    broadcast("EVT LED %d" % target)


# ------------------------------------------------------------------ 网络
def client_thread(conn, addr):
    log("client %s:%d connected" % (addr[0], addr[1]))
    with clients_lock:
        clients.append(conn)
    try:
        conn.sendall(("READY %s\n" % VERSION).encode("utf-8"))
    except Exception:
        pass

    buf = b""
    try:
        while True:
            data = conn.recv(1024)
            if not data:
                break
            buf += data
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                text = line.decode("utf-8", "ignore").strip("\r")
                if text.strip().upper() in ("EXIT", "QUIT"):
                    try:
                        conn.sendall(b"BYE\n")
                    except Exception:
                        pass
                    log("exit requested by %s" % addr[0])
                    os._exit(0)
                process_line(text)
    except Exception:
        pass
    finally:
        with clients_lock:
            if conn in clients:
                clients.remove(conn)
        try:
            conn.close()
        except Exception:
            pass
        log("client %s:%d disconnected" % (addr[0], addr[1]))


def tcp_server(port):
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        srv.bind(("0.0.0.0", port))
    except Exception as exc:
        log("bind %d failed: %s" % (port, exc))
        return
    srv.listen(5)
    log("TCP listening on 0.0.0.0:%d" % port)
    while True:
        try:
            conn, addr = srv.accept()
        except Exception:
            break
        t = threading.Thread(target=client_thread, args=(conn, addr))
        t.daemon = True
        t.start()


# ------------------------------------------------------------------ 串口
def stdio_loop():
    """串口控制台模式：关闭终端回显，避免指令被重复显示"""
    fd = None
    saved = None
    try:
        import termios
        fd = sys.stdin.fileno()
        if os.isatty(fd):
            saved = termios.tcgetattr(fd)
            attrs = termios.tcgetattr(fd)
            attrs[3] = attrs[3] & ~termios.ECHO
            termios.tcsetattr(fd, termios.TCSANOW, attrs)
    except Exception as exc:
        log("disable echo failed: %s" % exc)

    log("stdio mode ready")
    try:
        while True:
            try:
                line = sys.stdin.readline()
            except Exception:
                break
            if not line:
                break
            if line.strip().upper() in ("EXIT", "QUIT"):
                sys.stdout.write("BYE\n")
                sys.stdout.flush()
                break
            reply = handle_command(line)
            if reply is not None:
                sys.stdout.write(reply + "\n")
                sys.stdout.flush()
    finally:
        if saved is not None:
            try:
                termios.tcsetattr(fd, termios.TCSANOW, saved)
            except Exception:
                pass


# ------------------------------------------------------------------ main

_udp_sock = None


def udp_server(port):
    """无连接通道：一个数据报就是一条（或几条）指令，回复发给来源地址"""
    global _udp_sock
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    try:
        sock.bind(("0.0.0.0", port))
    except Exception as exc:
        log("udp bind failed: %s" % exc)
        return
    _udp_sock = sock
    log("udp listen %d" % port)
    while True:
        try:
            data, addr = sock.recvfrom(2048)
        except Exception:
            continue
        with udp_lock:
            udp_clients.add(addr)
        for line in data.decode("utf-8", "ignore").splitlines():
            line = line.strip()
            if not line:
                continue
            if line.upper() in ("EXIT", "QUIT"):
                try:
                    sock.sendto(b"BYE\n", addr)
                except Exception:
                    pass
                with udp_lock:
                    udp_clients.discard(addr)
                continue
            reply = handle_command(line)
            if reply:
                try:
                    sock.sendto((reply + "\n").encode("utf-8"), addr)
                except Exception:
                    pass


def main():
    global verbose
    parser = argparse.ArgumentParser(description="i.MX6ULL board agent")
    parser.add_argument("--tcp", type=int, default=0, help="TCP 监听端口，0 表示不启动")
    parser.add_argument("--udp", type=int, default=0, help="UDP 监听端口，0 表示不启动")
    parser.add_argument("--stdio", action="store_true", help="从标准输入读取指令（串口控制台）")
    parser.add_argument("--daemon", action="store_true", help="后台运行")
    parser.add_argument("--quiet", action="store_true", help="减少日志输出")
    parser.add_argument("--touch-test", action="store_true", help="仅打印触摸/按键事件")
    args = parser.parse_args()

    verbose = not args.quiet

    if args.daemon:
        try:
            pid = os.fork()
            if pid > 0:
                sys.exit(0)
            os.setsid()
            pid = os.fork()
            if pid > 0:
                sys.exit(0)
        except Exception:
            pass

    led_set(False)
    beep_stop()

    if args.touch_test:
        verbose = True

    if args.tcp > 0:
        t = threading.Thread(target=tcp_server, args=(args.tcp,))
        t.daemon = True
        t.start()
    elif not args.stdio and args.udp <= 0:
        parser.error("至少需要 --tcp <port>、--udp <port> 或 --stdio")

    if args.udp > 0:
        u = threading.Thread(target=udp_server, args=(args.udp,))
        u.daemon = True
        u.start()

    keys = threading.Thread(target=input_loop, args=(KEY_DEV, False))
    keys.daemon = True
    keys.start()

    touch = threading.Thread(target=input_loop, args=(TOUCH_DEV, True))
    touch.daemon = True
    touch.start()

    def on_signal(signum, frame):
        led_blink(0)
        led_set(False)
        beep_stop()
        sys.exit(0)

    signal.signal(signal.SIGINT, on_signal)
    signal.signal(signal.SIGTERM, on_signal)

    if args.stdio:
        broadcast("READY %s" % VERSION)
        stdio_loop()
    else:
        log("agent running, Ctrl-C to stop")
        while True:
            time.sleep(1)


if __name__ == "__main__":
    main()
