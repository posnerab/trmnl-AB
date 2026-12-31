"""Install the OG-only hooks in a disposable checkout of the audited tag."""
from pathlib import Path
import shutil
import subprocess
import sys

root = Path(sys.argv[1]).resolve()
src = Path(__file__).resolve().parent
revision = subprocess.check_output(['git', '-C', root, 'rev-parse', 'HEAD'], text=True).strip()
if revision != '248239c46eea48c9c144cd78b0c496151bb9a102':
    sys.exit('Expected official TRMNL v1.8.23')
hooks = {
    'wifi_session.cpp': ('      if (should_show_error_now) {',
                         '      reserveFallback();\n      if (should_show_error_now) {'),
    'bl.cpp': ('  showImageTooBigIfNeeded(request_result);', '''  if (request_result == HTTPS_SUCCESS || request_result == HTTPS_NO_ERR) reserveOnline();
  else if (request_result == HTTPS_IMAGE_DOWNLOAD_FAILED || request_result == HTTPS_TIMED_OUT ||
           request_result == HTTPS_CLIENT_FAILED || request_result == HTTPS_UNABLE_TO_CONNECT ||
           request_result == HTTPS_RESPONSE_CODE_INVALID) reserveFallback();
  showImageTooBigIfNeeded(request_result);''')
}
for file, (before, after) in hooks.items():
    dst = root/'src'/file
    original = subprocess.check_output(['git','-C',root,'show','HEAD:src/'+file],text=True)
    updated = 'void reserveFallback();\nvoid reserveOnline();\n' + original.replace(before, after)
    if original.count(before) != 1 or dst.read_text() not in (original,updated):
        sys.exit('Unexpected source: '+file)
    dst.write_text(updated)
for file, directory in [('reserve.cpp','src'),('reserve_select.h','include'),('panel.h','include')]:
    shutil.copyfile(src/file,root/directory/file)
