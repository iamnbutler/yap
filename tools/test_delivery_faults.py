from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess

faults = [
    ("control", "", "", 0),
    ("old cutoff", "if(eligible&&mask==1)", "if(false&&eligible&&mask==1)", 19),
    ("ordinary mismatch", "if(mask==4)return candidate?-2:0;", "if(mask==4)return 1;", 1),
    ("unverified typography", "if(eligible&&mask==1)*next=[value copy];",
     "if(eligible&&mask==1)return 1;", 19),
    ("exact claim", "rendered||candidate?16:15", "15", 19),
    ("missing count", "return before.range.location>=0", "if(after.count<0)return true;return before.range.location>=0", 22),
    ("lost focus", "if(!pos&&missing&&!locked", "if(false&&!pos&&missing&&!locked", 23),
    ("late quotes", "lateQuotes=webQuotes&&slackComposer();", "lateQuotes=false;", 25),
    ("two final reads", "||!cursor.confirmOnce(t,retry)", "", 24),
    ("scope leak", "lateQuotes=webQuotes&&slackComposer();", "lateQuotes=webQuotes;", 21),
    ("ignored interruption", "return stopActivity!=inputActivity();", "return false;", 26),
    ("partial image", "if(first<lastPart)", "if(false&&first<lastPart)", 29),
    ("early exact claim", "if(lateQuotes&&!reviewed", "if(false&&lateQuotes&&!reviewed", 31),
]
with TemporaryDirectory(dir="build") as work:
    root = Path(work)
    for f in ("gate.hpp", "cursor.hpp", "delivery_fault.mm"):
        shutil.copy(Path("tests" if f.endswith(".mm") else "src") / f, root)
    good = Path("src/deliver.hpp").read_text()
    for name, match, replacement, expected in faults:
        if match and good.count(match)!=1:
            raise ValueError(name)
        (root/"deliver.hpp").write_text(good.replace(match, replacement, 1) if match else good)
        subprocess.run(["clang++","-std=c++23","-O1","-fobjc-arc","-framework","Foundation",
                        "delivery_fault.mm","-o","test"],cwd=root,check=True)
        proc = subprocess.run(["./test"],cwd=root,capture_output=True,text=True,timeout=15)
        if proc.returncode!=expected:
            raise RuntimeError(name, proc.returncode, expected, proc.stderr)
        print(name, proc.returncode, flush=True)
