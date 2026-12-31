"""Test the production fallback on a host with a simulated e-paper panel."""
from pathlib import Path
import subprocess
import sys
import tempfile

src = Path(__file__).resolve().parent
fw = Path(sys.argv[1]).resolve()
for name in ('reserve.cpp', 'reserve_select.h','panel.h'):
    dest = 'src' if name.endswith('.cpp') else 'include'
    if (fw/dest/name).read_bytes() != (src/name).read_bytes():
        sys.exit('Rebuild candidate using current sources')
with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    for name in ('Arduino.h', 'display_internal.h', 'displayed_image.h', 'fonts.h', 'globals.h',
                 'misc/clock.h', 'sleep_session.h'):
        (root/name).parent.mkdir(parents=True, exist_ok=True)
        (root/name).touch()
    for name in ('test_calendar', 'test_wake'):
        subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-I', root, '-I',
                        fw/'include', src/(name+'.cpp'), '-o', root/name], check=True)
        subprocess.run([root/name], check=True)
