# -*- coding: utf-8 -*-
"""通过 SSH 连接正点原子 Ubuntu 虚拟机并探测交叉编译环境。"""
import paramiko
import sys

HOST = "192.168.1.103"
USER = "alientek"
PWD = "123"

CMD = r"""
echo "== os =="; cat /etc/os-release 2>/dev/null | head -3; uname -m
echo "== /opt =="; ls /opt 2>/dev/null
echo "== /usr/local/arm =="; ls /usr/local/arm 2>/dev/null
echo "== sdk =="; ls -d /opt/*/environment-setup-* 2>/dev/null
echo "== qmake =="; which qmake; qmake -v 2>/dev/null
echo "== gcc =="; which arm-linux-gnueabihf-g++ arm-linux-gnueabihf-gcc 2>/dev/null
ls /usr/local/arm/*/bin/*g++ 2>/dev/null | head -3
echo "== qt dirs =="; ls -d /opt/Qt* /opt/qt* /usr/local/Qt* 2>/dev/null
echo "== glibc =="; ldd --version | head -1
"""

client = paramiko.SSHClient()
client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
try:
    client.connect(HOST, username=USER, password=PWD, timeout=8,
                   allow_agent=False, look_for_keys=False)
except Exception as exc:
    print("connect failed:", exc)
    sys.exit(1)

stdin, stdout, stderr = client.exec_command(CMD, timeout=30)
print(stdout.read().decode("utf-8", "ignore"))
err = stderr.read().decode("utf-8", "ignore").strip()
if err:
    print("--- stderr ---")
    print(err[:800])
client.close()
