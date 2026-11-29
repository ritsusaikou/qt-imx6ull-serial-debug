# -*- coding: utf-8 -*-
"""在虚拟机里用 Yocto SDK 交叉编译 SerialNetTool，并取回二进制。"""
import os
import posixpath
import sys
import tarfile
import time

import paramiko

HOST, USER, PWD = "192.168.1.103", "alientek", "123"
SDK = "/opt/fsl-imx-x11/4.1.15-2.1.0/environment-setup-cortexa7hf-neon-poky-linux-gnueabi"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REMOTE_DIR = "/home/alientek/snt_build"
TARBALL = os.path.join(ROOT, "build", "snt_src.tar.gz")

os.makedirs(os.path.dirname(TARBALL), exist_ok=True)
with tarfile.open(TARBALL, "w:gz") as t:
    t.add(os.path.join(ROOT, "SerialNetTool.pro"), arcname="SerialNetTool.pro")
    t.add(os.path.join(ROOT, "src"), arcname="src")
print("源码包 %.1f KB" % (os.path.getsize(TARBALL) / 1024.0))

client = paramiko.SSHClient()
client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
client.connect(HOST, username=USER, password=PWD, timeout=10,
               allow_agent=False, look_for_keys=False)

sftp = client.open_sftp()
sftp.put(TARBALL, "/home/alientek/snt_src.tar.gz")
print("已上传")

cmd = (
    "set -e; cd /home/alientek; rm -rf snt_build; mkdir snt_build; cd snt_build; "
    "tar xzf ../snt_src.tar.gz; "
    ". %s >/dev/null; "
    "echo QT=$(qmake -query QT_VERSION); "
    "qmake SerialNetTool.pro CONFIG+=release; "
    "make -j4 2>&1 | tail -25; "
    "file SerialNetTool; ls -l SerialNetTool"
) % SDK

print("开始编译…")
t0 = time.time()
stdin, stdout, stderr = client.exec_command(cmd, timeout=900)
for line in stdout:
    sys.stdout.write(line)
    sys.stdout.flush()
err = stderr.read().decode("utf-8", "ignore").strip()
if err:
    print("--- stderr ---")
    print(err[-1500:])
print("耗时 %.1f s" % (time.time() - t0))

# 取回二进制
remote_bin = REMOTE_DIR + "/SerialNetTool"
local_bin = os.path.join(ROOT, "build", "vm", "SerialNetTool")
try:
    sftp.get(remote_bin, local_bin)
    print("已取回：%s (%.1f KB)" % (local_bin, os.path.getsize(local_bin) / 1024.0))
except Exception as exc:
    print("取回失败：", exc)

sftp.close()
client.close()
