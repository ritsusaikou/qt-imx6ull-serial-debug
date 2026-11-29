# -*- coding: utf-8 -*-
"""窗口截图（PrintWindow，不受遮挡影响）
用法: python capture.py <输出png> <等待秒> [程序参数...]
"""
import ctypes
import ctypes.wintypes as wt
import subprocess
import sys
import time

from PIL import Image

EXE = r"D:\Documents\大三上\嵌入式系统\嵌入式系统课设\Qt构建串口调试软件\dist\PC\SerialNetTool.exe"

user32 = ctypes.windll.user32
gdi32 = ctypes.windll.gdi32
user32.SetProcessDPIAware()


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG),
                ("biPlanes", wt.WORD), ("biBitCount", wt.WORD), ("biCompression", wt.DWORD),
                ("biSizeImage", wt.DWORD), ("biXPelsPerMeter", wt.LONG),
                ("biYPelsPerMeter", wt.LONG), ("biClrUsed", wt.DWORD),
                ("biClrImportant", wt.DWORD)]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [("bmiHeader", BITMAPINFOHEADER), ("bmiColors", wt.DWORD * 3)]


def grab(hwnd):
    rect = wt.RECT()
    user32.GetWindowRect(hwnd, ctypes.byref(rect))
    w = rect.right - rect.left
    h = rect.bottom - rect.top
    hdc = user32.GetWindowDC(hwnd)
    mem = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mem, bmp)
    ok = user32.PrintWindow(hwnd, mem, 2)

    bi = BITMAPINFO()
    bi.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
    bi.bmiHeader.biWidth = w
    bi.bmiHeader.biHeight = -h
    bi.bmiHeader.biPlanes = 1
    bi.bmiHeader.biBitCount = 32
    bi.bmiHeader.biCompression = 0
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mem, bmp, 0, h, buf, ctypes.byref(bi), 0)

    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mem)
    user32.ReleaseDC(hwnd, hdc)

    img = Image.frombuffer("RGB", (w, h), buf, "raw", "BGRX", 0, 1)
    return img, ok


out = sys.argv[1] if len(sys.argv) > 1 else "shot.png"
wait = float(sys.argv[2]) if len(sys.argv) > 2 else 2.0
extra = sys.argv[3:]

proc = subprocess.Popen([EXE] + extra)

hwnd = 0
for _ in range(60):
    time.sleep(0.25)
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def enum_cb(h, l):
        n = user32.GetWindowTextLengthW(h)
        if n:
            b = ctypes.create_unicode_buffer(n + 1)
            user32.GetWindowTextW(h, b, n + 1)
            if "调试终端" in b.value:
                found.append(h)
        return True

    user32.EnumWindows(enum_cb, 0)
    if found:
        hwnd = found[0]
        break

if not hwnd:
    print("window not found")
    sys.exit(1)

time.sleep(wait)
img, ok = grab(hwnd)
img.save(out)
print("saved", out, img.size, "printwindow_ok", ok, "pid", proc.pid)
