"""Runs a command for at most the given number of minutes.

Usage: run.py <minutes> <command> [arguments..]

Exit code is 75 if the time ran out. Other failures are also reported
as annotations, so they can be read without opening the full log.
"""
import collections, os, re, subprocess, sys, threading

timeLimitCode = 75
errorPattern = re.compile(
    r'fatal error|error C\d+|error LNK\d+|: error|^error|CMake Error'
    r'|\[ERROR\]|ERROR:|: FAILED|^FAILED',
    re.IGNORECASE)

limitMinutes = float(sys.argv[1])
command = subprocess.list2cmdline(sys.argv[2:])

tail = collections.deque(maxlen=40)
errors = []

def annotate(title, lines):
    text = '\n'.join(lines)[:3500]
    text = text.replace('%', '%25').replace('\r', '%0D').replace('\n', '%0A')
    print('::error title=' + title + '::' + text, flush=True)

def read(stream):
    for raw in stream:
        sys.stdout.buffer.write(raw)
        sys.stdout.buffer.flush()
        line = raw.decode('utf-8', 'replace').rstrip()
        if not line:
            continue
        tail.append(line)
        if len(errors) < 60 and errorPattern.search(line) and line not in errors:
            errors.append(line)

print('Running: ' + sys.argv[2], flush=True)
process = subprocess.Popen(
    command,
    shell=True,
    stdout=subprocess.PIPE,
    stderr=subprocess.STDOUT)
reader = threading.Thread(target=read, args=(process.stdout,), daemon=True)
reader.start()

timedOut = False
try:
    code = process.wait(timeout=limitMinutes * 60)
except subprocess.TimeoutExpired:
    timedOut = True
    code = timeLimitCode
    subprocess.call(['taskkill', '/T', '/F', '/PID', str(process.pid)])

# Compiler helper processes may keep the pipe open after the command exits.
reader.join(timeout=15)

if timedOut:
    print('Stopped after ' + str(limitMinutes) + ' minutes.', flush=True)
elif code != 0:
    found = list(errors)
    for index in range(0, len(found), 12):
        annotate('Errors', found[index:index + 12])
    annotate('Last lines', list(tail)[-25:])
    if code == timeLimitCode:
        code = 1

sys.stdout.flush()
os._exit(code if 0 <= code <= 255 else 1)
