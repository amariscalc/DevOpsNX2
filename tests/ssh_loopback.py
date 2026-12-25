#!/usr/bin/env python3
"""Isolated test fixture; no real user accounts, authentication or external hosts."""
import pathlib
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

def run_fixture(client):
    sshd = shutil.which("sshd") or "/usr/sbin/sshd"
    keygen = shutil.which("ssh-keygen")
    if not pathlib.Path(sshd).is_file() or not keygen:
        raise SystemExit("OpenSSH server and ssh-keygen are required for this optional test.")
    with tempfile.TemporaryDirectory(prefix="devopsnx2-ssh-") as tmp:
        root = pathlib.Path(tmp)
        key = root / "hostkey"
        subprocess.run([keygen, "-q", "-t", "ed25519", "-N", "", "-f", str(key)], check=True)
        pin = subprocess.check_output([keygen, "-lf", str(key)+".pub", "-E", "sha256"], text=True).split()[1]
        bad_pin = "SHA256:" + "A"*43
        assert pin != bad_pin
        config = root / "sshd_config"
        config.write_text(f"""HostKey {key}
ListenAddress 127.0.0.1
Port 22222
PasswordAuthentication no
KbdInteractiveAuthentication no
PubkeyAuthentication no
PermitRootLogin no
AllowUsers devopsnx2-nobody
PermitTTY no
AllowTcpForwarding no
PermitTunnel no
X11Forwarding no
AuthorizedKeysFile none
LogLevel ERROR
""")
        subprocess.run([sshd, "-t", "-f", str(config)], check=True)
        def one_case(mode, expected_pin, silent=False):
            errors=[]
            with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
                listener.bind(("127.0.0.1",0))
                listener.listen(1)
                listener.settimeout(12)
                port=listener.getsockname()[1]
                def serve():
                    try:
                        with listener.accept()[0] as connection:
                            if silent:
                                # Keep an accepted socket open without sending SSH bytes.
                                connection.settimeout(10)
                                try:
                                    while connection.recv(4096):
                                        pass
                                except (TimeoutError, ConnectionResetError):
                                    pass
                            else:
                                proc=subprocess.Popen([sshd,"-i","-f",str(config)],stdin=connection,stdout=connection,stderr=subprocess.PIPE)
                                try:
                                    _,err=proc.communicate(timeout=10)
                                except subprocess.TimeoutExpired:
                                    proc.kill(); _,err=proc.communicate()
                                if proc.returncode not in (0,255):
                                    errors.append(err.decode(errors="replace"))
                    except (TimeoutError,OSError) as exc:
                        errors.append(str(exc))
                thread=threading.Thread(target=serve,daemon=True)
                thread.start()
                result=subprocess.run([client,str(port),expected_pin,mode],capture_output=True,text=True,timeout=12)
                thread.join(12)
                if result.returncode or errors or thread.is_alive():
                    raise RuntimeError(f"{mode}: {result.stdout} {result.stderr} {errors}")
                print(result.stdout.strip())
        one_case("VERIFIED",pin)
        one_case("MISMATCH",bad_pin)
        one_case("CANCELLED",pin,silent=True)
        one_case("TIMEOUT",pin,silent=True)
        print("Four isolated loopback SSH integration checks passed.")
if __name__=="__main__":
    run_fixture(sys.argv[1])
