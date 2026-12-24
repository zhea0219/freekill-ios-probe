# SPDX-License-Identifier: GPL-3.0-or-later
import hashlib
from pathlib import Path
import tarfile
from urllib.request import urlopen

base = "https://raw.githubusercontent.com/Qsgs-Fans/FreeKill/90a199780781b774025c07bf9446c6a127375f71/src/network/"
sources = {
    base + "client_socket.cpp": "3d38eb7299d4322ec34f719bec48e9095c713adbb6fdc38363efee21c598a7b8",
    base + "client_socket.h": "9cf9af72da2509ef023bc6b259a97c729c7b0065e0b6710a0588cbbe119f3760",
    "https://www.lua.org/ftp/lua-5.4.8.tar.gz": "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae",
    "https://github.com/openssl/openssl/releases/download/openssl-3.5.10/openssl-3.5.10.tar.gz":
        "809c73022dfbda5dc7c6c6908cb838d59cbbace61c02f4e6b5cbf0b3c456ca03",
}

def fetch():
    root = Path(__file__).resolve().parent / "vendor"
    (root / "network").mkdir(parents=True, exist_ok=True)
    for url, digest in sources.items():
        folder = root / "network" if url.startswith(base) else root
        dest = folder / url.rsplit("/", 1)[1]
        if not dest.exists() or hashlib.sha256(dest.read_bytes()).hexdigest() != digest:
            with urlopen(url, timeout=90) as response:
                data = response.read()
            if hashlib.sha256(data).hexdigest() != digest:
                raise ValueError("Bad checksum: " + dest.name)
            dest.write_bytes(data)
        print("SHA256 OK", dest.name, flush=True)
        if dest.name.endswith(".tar.gz"):
            with tarfile.open(dest) as archive:
                archive.extractall(root, filter="data")

if __name__ == "__main__":
    fetch()
