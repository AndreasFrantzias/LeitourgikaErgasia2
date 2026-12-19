#!/usr/bin/env python3
#
# Grade the project: boot xv6 once per test program, run it, and score
# each item by matching its console output.
#
#   python3 grade.py               (all test programs and usertests -q)
#   python3 grade.py syscalltest   (only the named programs)
#
# Each program's console output is saved to grade-<program>.out.

import os, re, signal, subprocess, sys, time

# (program, item, points, regex matched against the program's console output)
ITEMS = [
    ('syscalltest', 'systrace_basic', 5,
     r'^systrace: pid (\d+) getpid\(\) = \1\nsystrace_basic: OK$'),
    ('syscalltest', 'systrace_error', 2, r'^systrace: pid \d+ close\(\) = -1$'),
    ('syscalltest', 'systrace_fork', 3,
     r'^systrace: pid (\d+) getpid\(\) = \1\nchild \1$'),
    ('syscalltest', 'memstat_size', 3, r'^memstat_size: OK$'),
    ('syscalltest', 'memstat_freemem', 3, r'^memstat_freemem: OK$'),
    ('syscalltest', 'memstat_nproc', 2, r'^memstat_nproc: OK$'),
    ('syscalltest', 'memstat_badptr', 2, r'^memstat_badptr: OK$'),
    ('vmtest', 'pgdump_levels', 6,
     r'(?s)\A(?=.*^pgdump 0x[0-9a-f]{16}$)(?=.*^\| va 0x0 pte )'
     r'(?=.*^\| va 0x3fc0000000 pte )(?=.*^\| \| \| va 0x3ffffff000 pte )'
     r'(?=.*^\| \| va 0x0 pte )'
     r'(?=.*^\| \| \| va 0x0 pte 0x[0-9a-f]{16} pa 0x[0-9a-f]{16}$)'),
    ('vmtest', 'resident_lazy', 3, r'^resident_lazy: OK$'),
    ('vmtest', 'resident_touch', 3, r'^resident_touch: OK$'),
    ('vmtest', 'resident_free', 3, r'^resident_free: OK$'),
    ('cowforktest', 'cow_bigfork', 8, r'^cow_bigfork: OK$'),
    ('cowforktest', 'cow_write', 7, r'^cow_write: OK$'),
    ('cowforktest', 'cow_copyout', 6, r'^cow_copyout: OK$'),
    ('cowforktest', 'cow_oom', 6, r'^cow_oom: OK$'),
    ('cowforktest', 'cow_copyout_oom', 3, r'^cow_copyout_oom: OK$'),
    ('cowforktest', 'cow_savings', 5, r'^cow_savings: OK$'),
    ('shmtest', 'shm_share', 7, r'^shm_share: OK$'),
    ('shmtest', 'shm_attach', 5, r'^shm_attach: OK$'),
    ('shmtest', 'shm_detach', 5, r'^shm_detach: OK$'),
    ('shmtest', 'shm_sbrk', 3, r'^shm_sbrk: OK$'),
    ('shmtest', 'shm_free', 5, r'^shm_free: OK$'),
    ('shmtest', 'shm_resident', 1, r'^shm_resident: OK$'),
    ('shmtest', 'shm_errors', 4, r'^shm_errors: OK$'),
]

USERTESTS_PENALTY = 30
DONE = r'^(ALL TESTS PASSED|SOME TESTS FAILED)$'


def build():
    """Build xv6 from scratch. Returns False if the build failed."""
    subprocess.run(['make', 'clean'], check=True, stdout=subprocess.DEVNULL)
    result = subprocess.run(['make', 'kernel/kernel', 'fs.img'],
                            stdout=subprocess.DEVNULL)
    return result.returncode == 0


def run_xv6(command, timeout):
    """Boot a fresh xv6 and run command in its shell. Returns the console
    output and a problem: None if the command finished, otherwise why not."""
    subprocess.run(['rm', '-f', 'fs.img'], check=True)
    subprocess.run(['make', 'fs.img'], check=True, stdout=subprocess.DEVNULL)
    qemu = subprocess.Popen(['make', 'qemu'], stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            start_new_session=True)
    os.set_blocking(qemu.stdout.fileno(), False)
    out = bytearray()
    text = ''
    sent = False
    problem = 'timed out'
    deadline = time.time() + timeout
    try:
        while time.time() < deadline:
            time.sleep(0.5)
            try:
                out.extend(os.read(qemu.stdout.fileno(), 65536) or b'')
            except BlockingIOError:
                pass
            text = out.decode('utf-8', 'replace').replace('\r', '')
            if not sent and '$ ' in text:
                qemu.stdin.write(command.encode() + b'\n')
                qemu.stdin.flush()
                sent = True
            if sent and re.search(DONE, text, re.M):
                problem = None
                break
            if 'panic: ' in text:
                problem = 'kernel panic'
                break
            if qemu.poll() is not None:
                problem = 'QEMU exited'
                break
    finally:
        os.killpg(qemu.pid, signal.SIGKILL)
        qemu.wait()
    return text, problem


def run(name, command, timeout):
    """Run command, save its console output to grade-<name>.out, and report
    a problem if it didn't finish."""
    output, problem = run_xv6(command, timeout)
    log = f'grade-{name}.out'
    with open(log, 'w') as f:
        f.write(output)
    if problem:
        print(f'{command}: {problem}; console output is in {log}')
    return output


def main():
    os.chdir(os.path.dirname(os.path.abspath(__file__)))
    programs = list(dict.fromkeys(p for p, _, _, _ in ITEMS))
    selected = sys.argv[1:] or programs
    unknown = [p for p in selected if p not in programs]
    if unknown:
        sys.exit(f'unknown test program: {" ".join(unknown)} '
                 f'(choose from {" ".join(programs)})')
    if not build():
        print(f'Build failed. Score: 0/{sum(p for _, _, p, _ in ITEMS)}')
        return

    score = total = 0
    for program in selected:
        output = run(program, program, timeout=120)
        for p, item, points, regex in ITEMS:
            if p != program:
                continue
            ok = re.search(regex, output, re.M) is not None
            score += points if ok else 0
            total += points
            print(f'{program} {item}: {"OK" if ok else "FAIL"} '
                  f'{points if ok else 0}/{points}')

    if sys.argv[1:]:
        print(f'Score: {score}/{total}')
        return
    output = run('usertests', 'usertests -q', timeout=600)
    if re.search(r'^ALL TESTS PASSED$', output, re.M):
        print('usertests -q: OK')
    else:
        print(f'usertests -q: FAIL (-{USERTESTS_PENALTY})')
        score -= USERTESTS_PENALTY
    print(f'Score: {max(score, 0)}/{total}')


if __name__ == '__main__':
    main()
