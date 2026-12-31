import os, re, shutil, subprocess, sys, time
from pathlib import Path
os.chdir("out")
total = sum(p.stat().st_size for p in Path(".").rglob("*.obj"))
print(f"objects: {total / 1e9:.2f} GB", flush=True)
subprocess.run(["powershell", "-c", "Get-MpComputerStatus | Select RealTimeProtectionEnabled; Get-MpPreference | Select ExclusionPath, DisableRealtimeMonitoring; Get-PhysicalDisk | ft; Get-CimInstance Win32_PageFileUsage | ft; Get-CimInstance Win32_Processor | Select Name, NumberOfLogicalProcessors; Get-CimInstance Win32_OperatingSystem | Select TotalVisibleMemorySize, FreePhysicalMemory"])
command = subprocess.run(["ninja", "-f", "build-Release.ninja", "-t", "commands", "-s", "Release/AyuGram.exe"], stdout=subprocess.PIPE, text=True).stdout
print(command[:3000], flush=True)
start = time.time()
subprocess.run(["ninja", "-d", "keeprsp", "-f", "build-Release.ninja", "Release/AyuGram.exe"], stdout=subprocess.DEVNULL)
print(f"relink through ninja: {time.time() - start:.1f} s", flush=True)
exe, rest = re.search(r' -- ("[^"]*link\.exe"|\S*link\.exe) (.*?)(?: && |"?\n|$)', command).groups()
rest = re.sub(r"/(out|implib|pdb):\S+", "", rest)
print(rest)
tools = Path(os.environ["VCINSTALLDIR"])
newer = sorted((tools / "Tools/MSVC").glob("*/bin/HostX64/x64/link.exe"))[-1]
lld = tools / "Tools/Llvm/x64/bin/lld-link.exe"
for name, program, extra in (
        ("same", exe, "/time+"), ("no icf", exe, "/time+ /OPT:NOICF"), (f"newer {newer}", f'"{newer}"', "/time+"),
        ("lld", f'"{lld}"', "/OPT:REF /OPT:ICF /time"), ("lld safe", f'"{lld}"', "/OPT:REF /OPT:SAFEICF")):
    start = time.time()
    done = subprocess.run(f"{program} {rest} {extra} /out:trial.exe", stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", shell=False)
    size = Path("trial.exe").stat().st_size if Path("trial.exe").exists() else 0
    print(f"== {name}: {time.time() - start:.1f} s, code {done.returncode}, {size} bytes\n{done.stdout[-3500:]}", flush=True)
    Path("trial.exe").unlink(missing_ok=True)
