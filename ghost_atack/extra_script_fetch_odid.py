"""
extra_script_fetch_odid.py
---------------------------
Baixa automaticamente opendroneid.c/h do repositorio oficial
opendroneid-core-c antes da compilacao, caso ainda nao estejam
presentes em lib/OpenDroneID/.
"""
import os
import sys
try:
    from urllib.request import urlopen
except ImportError:
    from urllib2 import urlopen

Import("env")  # noqa: F821

PROJECT_DIR = env["PROJECT_DIR"]  # noqa: F821
ODID_DIR = os.path.join(PROJECT_DIR, "lib", "OpenDroneID")

FILES = {
    "opendroneid.h":
        "https://raw.githubusercontent.com/opendroneid/"
        "opendroneid-core-c/master/libopendroneid/opendroneid.h",
    "opendroneid.c":
        "https://raw.githubusercontent.com/opendroneid/"
        "opendroneid-core-c/master/libopendroneid/opendroneid.c",
}


def fetch(url, dest):
    print("  [ODID] baixando: %s" % url)
    try:
        resp = urlopen(url, timeout=30)
        data = resp.read()
    except Exception as e:
        print("  [ODID] ERRO ao baixar %s: %s" % (url, e))
        sys.exit(1)
    with open(dest, "wb") as f:
        f.write(data)
    print("  [ODID] gravado: %s (%d bytes)" % (dest, len(data)))


def main():
    if not os.path.isdir(ODID_DIR):
        os.makedirs(ODID_DIR)

    need = False
    for name in FILES.keys():
        path = os.path.join(ODID_DIR, name)
        if (not os.path.isfile(path)) or os.path.getsize(path) < 1000:
            need = True
            break

    if not need:
        print("[ODID] opendroneid.c/.h ja presentes - ok")
        return

    print("[ODID] arquivos ausentes - baixando do GitHub...")
    for name, url in FILES.items():
        fetch(url, os.path.join(ODID_DIR, name))
    print("[ODID] concluido.")


main()
