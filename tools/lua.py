"""Send one command to the companion Lua mod: python tools/lua.py "envset gloom"

Writes the line to dev-section-lua-cmd.txt in the same Temp folder the C mod's command file uses (read from its log,
else the HellForge environment Temp), then prints the new DSLUA lines from mod-lua.dev-section-lua.log for 3 s.
"""
import glob, os, sys, time

HF = os.environ.get("HELLFORGE_DIR", "HellForge")
LOGS = os.path.join(HF, "logs", "sessions")
TEMP = os.path.join(HF, "userdata", "environment", "Temp")

def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    session = max(glob.glob(os.path.join(LOGS, "*")), key=os.path.getmtime)
    ds_log = os.path.join(session, "mod-riggs.dev-section.log")
    tmp_dir = TEMP
    if os.path.exists(ds_log):
        with open(ds_log, encoding="utf-8", errors="replace") as f:
            for line in f:
                if "CMD channel: reading " in line:
                    tmp_dir = os.path.dirname(line.split("CMD channel: reading ", 1)[1].split(" every ")[0].strip())
    cmd = os.path.join(tmp_dir, "dev-section-lua-cmd.txt")
    lua_log = os.path.join(session, "mod-lua.dev-section-lua.log")
    start = os.path.getsize(lua_log) if os.path.exists(lua_log) else 0
    with open(cmd + ".tmp", "w", encoding="utf-8") as f:
        f.write(" ".join(sys.argv[1:]) + "\n")
    os.replace(cmd + ".tmp", cmd)
    print("sent to", cmd)
    time.sleep(3)
    if os.path.exists(lua_log):
        with open(lua_log, encoding="utf-8", errors="replace") as f:
            f.seek(start)
            sys.stdout.write(f.read())
    else:
        print("no", lua_log, "yet (is the companion mod loaded?)")

if __name__ == "__main__":
    main()
