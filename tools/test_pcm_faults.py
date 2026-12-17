from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess

cases = [
    ("control", "", "", 0),
    ("temporary stop at end", "n?AVAudioConverterInputStatus_NoDataNow:AVAudioConverterInputStatus_EndOfStream",
     "AVAudioConverterInputStatus_NoDataNow", 1),
    ("erase last sample", "tail=out;", "out.floatChannelData[0][out.frameLength-1]=0;tail=out;", 3),
    ("invert last sample", "tail=out;", "out.floatChannelData[0][out.frameLength-1]*=-1;tail=out;", 3),
    ("first pull only", "offset+=count;", "offset=n;", 4),
    ("ignored refusal", "if(!accept(out,false))return false;", "accept(out,false);", 13)
]
with TemporaryDirectory(dir="build") as work:
    root = Path(work)
    shutil.copy("tests/pcm_test.mm", root)
    good = Path("src/speech.h").read_text()
    for label, before, after, expected in cases:
        if before and good.count(before)!=1:
            raise ValueError(label)
        (root/"speech.h").write_text(good.replace(before, after, 1) if before else good)
        subprocess.run(["clang++","-std=c++23","-O2","-fobjc-arc","-framework","Foundation",
                        "-framework","AVFoundation","pcm_test.mm","-o","test"],cwd=root,check=True)
        proc = subprocess.run(["./test"],cwd=root,capture_output=True,text=True,timeout=30)
        if proc.returncode!=expected:
            raise RuntimeError(label,proc.returncode,expected,proc.stdout,proc.stderr)
        print(label,proc.returncode,flush=True)
