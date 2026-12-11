"""Configures and builds the Release version of Telegram on Windows x64."""
import os, re, subprocess, sys

root = os.path.realpath(os.path.join(os.path.dirname(__file__), '..', '..'))
telegram = os.path.join(root, 'Telegram')
out = os.path.join(root, 'out')

def run(arguments, cwd):
    sys.stdout.flush()
    code = subprocess.call(arguments, cwd=cwd)
    if code != 0:
        sys.exit(code if 0 < code <= 255 else 1)

apiId = os.environ.get('API_ID', '').strip()
apiHash = os.environ.get('API_HASH', '').strip()
if apiId and apiHash:
    api = ['-D', 'TDESKTOP_API_ID=' + apiId, '-D', 'TDESKTOP_API_HASH=' + apiHash]
else:
    print('::warning::No API credentials, building with the test ones: login will not work.')
    api = ['-D', 'TDESKTOP_API_TEST=ON']

run([
    sys.executable,
    'configure.py',
    '-G', 'Ninja Multi-Config',
] + api + [
    '-D', 'CMAKE_CONFIGURATION_TYPES=Release',
    '-D', 'CMAKE_MSVC_DEBUG_INFORMATION_FORMAT=',
    '-D', 'DESKTOP_APP_DISABLE_AUTOUPDATE=ON',
    '-D', 'DESKTOP_APP_DISABLE_CRASH_REPORTS=ON',
], telegram)

ninja = 'ninja'
with open(os.path.join(out, 'CMakeCache.txt'), encoding='utf-8', errors='replace') as file:
    for line in file:
        match = re.match(r'CMAKE_MAKE_PROGRAM:[A-Z]+=(.+)', line)
        if match:
            ninja = match.group(1).strip()

# Compile the changed sources first, so that mistakes in them show up early.
sources = [
    'boxes/background_box',
    'boxes/background_preview_box',
    'data/data_wall_paper',
    'history/history_widget',
    'settings/sections/settings_chat',
    'ui/chat/chat_theme',
    'window/section_widget',
    'window/themes/window_theme',
    'window/themes/window_theme_video',
    'window/window_session_controller',
]
targets = subprocess.run(
    [ninja, '-f', 'build-Release.ninja', '-t', 'targets', 'all'],
    cwd=out,
    capture_output=True,
    text=True).stdout.splitlines()
objects = []
for line in targets:
    target = line.rsplit(': ', 1)[0]
    path = target.replace('\\', '/')
    for source in sources:
        if path.endswith('SourceFiles/' + source + '.cpp.obj'):
            objects.append(target)
print('Changed sources found: ' + str(len(objects)) + ' of ' + str(len(sources)))
if objects:
    run([ninja, '-f', 'build-Release.ninja', '-k', '0'] + objects, out)

run(['cmake', '--build', '.', '--config', 'Release', '--parallel'], out)
