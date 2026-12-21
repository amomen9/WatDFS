# End-to-end tests of WatDFS: real servers and FUSE clients, driven with system calls.
# Usage: python3 run_tests.py A2|A3 <directory with the built binaries> [--preload lib.so] [--json out.json]
import argparse
import errno
import json
import os
import random
import re
import shutil
import signal
import stat
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor

INTERVAL = 2
EXPIRED = INTERVAL + 0.3
LONG_INTERVAL = 4  # for the reader in freshness: one RPC can take 44 ms on one machine, and an open and a close need about 25


# One server and its clients, each with a cache and a mount directory of its own.
class Env:
    def __init__(self, bin_dir, intervals, preload=None, file_limit=None):
        self.root = tempfile.mkdtemp(prefix='watdfs_test_')
        self.server_dir = self.path('server')
        os.mkdir(self.server_dir)
        self.environ = dict(os.environ)
        if preload:
            self.environ['LD_PRELOAD'] = preload

        def limit():
            import resource
            if file_limit:
                resource.setrlimit(resource.RLIMIT_FSIZE, (file_limit, file_limit))

        ### Python ignores SIGXFSZ, and the server keeps that, so a write over the limit fails with EFBIG
        self.server = subprocess.Popen([os.path.join(bin_dir, 'watdfs_server'), self.server_dir], cwd=self.root,
                                       env=self.environ, stdout=subprocess.PIPE, restore_signals=False,
                                       stderr=open(self.path('server.err'), 'w'), preexec_fn=limit, text=True)
        for _ in range(2):
            name, value = re.search(r'(SERVER_\w+)=(\S+)', self.server.stdout.readline()).groups()
            self.environ[name] = value
        self.clients = []
        for i, interval in enumerate(intervals):
            cwd, cache, mount = (self.path('%s%d' % (n, i)) for n in ('client', 'cache', 'mount'))
            for d in (cwd, cache, mount):
                os.mkdir(d)
            proc = subprocess.Popen([os.path.join(bin_dir, 'watdfs_client'), '-s', '-f', '-o', 'direct_io', cache, mount],
                                    cwd=cwd, env=dict(self.environ, CACHE_INTERVAL_SEC=str(interval)),
                                    stdout=open(self.path('client%d.out' % i), 'w'),
                                    stderr=open(self.path('client%d.err' % i), 'w'))
            self.clients.append(proc)
            end = time.time() + 15
            while not os.path.ismount(mount):
                if proc.poll() is not None or time.time() > end:
                    raise RuntimeError('client %d did not mount' % i)
                time.sleep(0.02)

    def path(self, *parts):
        return os.path.join(self.root, *parts)

    def mnt(self, i, name):
        return self.path('mount%d' % i, name)

    def srv(self, name):
        return self.path('server', name)

    def rpc_calls(self, i):
        return re.findall(r'^rpcCall\((\w+)\)$', read_file(self.path('client%d' % i, 'rpc_client.log')).decode(), re.M)

    # Unmounts everything and reports processes that crashed or that a sanitizer complained about.
    def close(self):
        problems = []
        for i, proc in enumerate(self.clients):
            if proc.poll() is not None:
                problems.append('client %d ended early with %s' % (i, proc.returncode))
            mount = self.path('mount%d' % i)
            ### a release that is still uploading keeps the mount busy; -z is only for a file left open by a failed test
            if not wait_for(lambda: not os.path.ismount(mount) or subprocess.run(['fusermount', '-u', mount], stderr=subprocess.DEVNULL).returncode == 0):
                subprocess.run(['fusermount', '-uz', mount])
        for i, proc in enumerate(self.clients):
            try:
                if proc.wait(20) != 0:
                    problems.append('client %d returned %s' % (i, proc.returncode))
            except subprocess.TimeoutExpired:
                proc.kill()
                problems.append('client %d did not stop' % i)
        if self.server.poll() is not None:
            problems.append('server ended early with %s' % self.server.returncode)
        else:
            self.server.send_signal(signal.SIGTERM)
        self.server.wait(20)
        for f in os.listdir(self.root):
            if f.endswith('.err'):
                text = read_file(self.path(f)).decode(errors='replace')
                for line in re.findall(r'.*(?:ERROR: \w*Sanitizer|WARNING: ThreadSanitizer|runtime error).*', text):
                    problems.append(f + ': ' + line)
        if not problems:
            shutil.rmtree(self.root)
        return problems


def read_file(path):
    with open(path, 'rb') as f:
        return f.read()


# Release is asynchronous, so an open that comes right after a close is repeated on EMFILE.
def op(path, flags, mode=0o664, retry=True):
    end = time.time() + 10
    while True:
        try:
            return os.open(path, flags, mode)
        except OSError as e:
            if not retry or e.errno != errno.EMFILE or time.time() > end:
                raise
            time.sleep(0.01)


def put(path, data, flags=os.O_CREAT | os.O_WRONLY):
    fd = op(path, flags)
    try:
        view = memoryview(data)
        while len(view):
            view = view[os.write(fd, view):]
    finally:
        os.close(fd)
    os.close(op(path, os.O_RDONLY))  # succeeds only after the release, so the server has the file now


def get(path):
    fd = op(path, os.O_RDONLY)
    try:
        parts = []
        while True:
            part = os.read(fd, 1 << 20)
            if not part:
                return b''.join(parts)
            parts.append(part)
    finally:
        os.close(fd)


def error_of(function, *args, **kwargs):
    try:
        result = function(*args, **kwargs)
        if function in (op, os.open):
            os.close(result)
        return 'no error'
    except OSError as e:
        return errno.errorcode[e.errno]


def wait_for(condition, seconds=10):
    end = time.time() + seconds
    while not condition():
        if time.time() > end:
            return False
        time.sleep(0.02)
    return True


def check(observed, expected):
    if observed != expected:
        raise AssertionError('expected %.80r, observed %.80r' % (expected, observed))


# ---------------------------------------------------------------- both parts
def mount_root(e):
    check(stat.S_ISDIR(os.stat(e.mnt(0, '')).st_mode), True)


def write_read(e):
    put(e.mnt(0, 'f'), b'a\0b\0c')
    check(get(e.mnt(0, 'f')), b'a\0b\0c')
    check(wait_for(lambda: read_file(e.srv('f')) == b'a\0b\0c'), True)


def reopen(e):
    for i in range(5):
        data = b'value %d' % i
        put(e.mnt(0, 'reopen'), data, os.O_CREAT | os.O_WRONLY | os.O_TRUNC)
        check(get(e.mnt(0, 'reopen')), data)


def empty_file(e):
    os.close(op(e.mnt(0, 'empty'), os.O_CREAT | os.O_WRONLY))
    check(get(e.mnt(0, 'empty')), b'')
    check(os.stat(e.mnt(0, 'empty')).st_size, 0)


def large_file(e):
    data = random.Random(1).randbytes(300000)
    put(e.mnt(0, 'large'), data)
    check(wait_for(lambda: read_file(e.srv('large')) == data), True)
    check(get(e.mnt(1, 'large')) == data, True)


def exact_chunks(e):
    for size in (65534, 65535, 65536, 131070):
        data = random.Random(size).randbytes(size)
        put(e.mnt(0, 'chunk%d' % size), data)
        check(get(e.mnt(1, 'chunk%d' % size)) == data, True)


def append(e):
    put(e.mnt(0, 'append'), b'one')
    put(e.mnt(0, 'append'), b'two', os.O_WRONLY | os.O_APPEND)
    check(wait_for(lambda: read_file(e.srv('append')) == b'onetwo'), True)


def exclusive_create(e):
    os.close(op(e.mnt(0, 'excl'), os.O_CREAT | os.O_EXCL | os.O_RDWR))
    check(error_of(os.open, e.mnt(0, 'excl'), os.O_CREAT | os.O_EXCL | os.O_RDWR), 'EEXIST')


def missing_file(e):
    check(error_of(os.stat, e.mnt(0, 'never')), 'ENOENT')
    check(error_of(op, e.mnt(0, 'never'), os.O_RDONLY), 'ENOENT')
    put(e.mnt(0, 'gone'), b'x')
    get(e.mnt(0, 'gone'))
    os.remove(e.srv('gone'))
    check(error_of(os.stat, e.mnt(0, 'gone')), 'ENOENT')


def offsets(e):
    fd = op(e.mnt(0, 'offsets'), os.O_CREAT | os.O_RDWR)
    os.pwrite(fd, b'0123456789', 0)
    os.pwrite(fd, b'XY', 4)
    os.pwrite(fd, b'end', 12)
    check(os.pread(fd, 4, 3), b'3XY6')
    check(os.pread(fd, 100, 0), b'0123XY6789\0\0end')
    check(os.pread(fd, 10, 50), b'')
    os.close(fd)


def truncate_utime(e):
    put(e.mnt(0, 'trunc'), b'0123456789')
    wait_for(lambda: error_of(os.truncate, e.mnt(0, 'trunc'), 3) == 'no error')
    check(read_file(e.srv('trunc')), b'012')
    os.truncate(e.mnt(0, 'trunc'), 5)
    check(read_file(e.srv('trunc')), b'012\0\0')
    os.utime(e.mnt(0, 'trunc'), ns=(1000 * 10**9 + 7, 2000 * 10**9 + 9))
    check(os.stat(e.srv('trunc')).st_mtime_ns, 2000 * 10**9 + 9)
    check(os.stat(e.mnt(0, 'trunc')).st_mtime_ns, 2000 * 10**9 + 9)


def fsync(e):
    fd = op(e.mnt(0, 'fsync'), os.O_CREAT | os.O_RDWR)
    os.write(fd, b'flushed')
    os.fsync(fd)
    check(read_file(e.srv('fsync')), b'flushed')
    os.close(fd)


def permissions(e):
    put(e.srv('perm'), b'secret')
    os.chmod(e.srv('perm'), 0o440)
    check(stat.S_IMODE(os.stat(e.mnt(0, 'perm')).st_mode), 0o440)
    check(get(e.mnt(0, 'perm')), b'secret')
    check(wait_for(lambda: error_of(op, e.mnt(0, 'perm'), os.O_WRONLY) == 'EACCES'), True)
    os.chmod(e.srv('perm'), 0)
    check(error_of(op, e.mnt(1, 'perm'), os.O_RDONLY), 'EACCES')
    check(os.stat(e.mnt(1, 'perm')).st_size, 6)


def subdirectory(e):
    os.makedirs(e.srv('d1/d2'))
    put(e.srv('d1/d2/f'), b'deep')
    check(get(e.mnt(0, 'd1/d2/f')), b'deep')
    put(e.mnt(0, 'd1/d2/new'), b'made here')
    check(wait_for(lambda: read_file(e.srv('d1/d2/new')) == b'made here'), True)


# ---------------------------------------------------------------- A2 only
# The argument types of Section 4.1, as (input, output, array, type); 1 is char, 3 int and 4 long.
PROTOCOL = {
    'getattr': [(1, 0, 1, 1), (0, 1, 1, 1), (0, 1, 0, 3)],
    'mknod': [(1, 0, 1, 1), (1, 0, 0, 3), (1, 0, 0, 4), (0, 1, 0, 3)],
    'open': [(1, 0, 1, 1), (1, 1, 1, 1), (0, 1, 0, 3)],
    'release': [(1, 0, 1, 1), (1, 0, 1, 1), (0, 1, 0, 3)],
    'read': [(1, 0, 1, 1), (0, 1, 1, 1), (1, 0, 0, 4), (1, 0, 0, 4), (1, 0, 1, 1), (0, 1, 0, 3)],
    'write': [(1, 0, 1, 1), (1, 0, 1, 1), (1, 0, 0, 4), (1, 0, 0, 4), (1, 0, 1, 1), (0, 1, 0, 3)],
    'truncate': [(1, 0, 1, 1), (1, 0, 0, 4), (0, 1, 0, 3)],
    'fsync': [(1, 0, 1, 1), (1, 0, 1, 1), (0, 1, 0, 3)],
    'utimensat': [(1, 0, 1, 1), (1, 0, 1, 1), (0, 1, 0, 3)],
}


def protocol(e):
    fd = op(e.mnt(0, 'protocol'), os.O_CREAT | os.O_RDWR)
    os.write(fd, b'x' * 70000)
    os.pread(fd, 70000, 0)
    os.fsync(fd)
    os.close(fd)
    os.truncate(e.mnt(0, 'protocol'), 10)
    os.utime(e.mnt(0, 'protocol'))
    log = read_file(e.path('client0', 'rpc_client.log')).decode()
    seen = set()
    for name, types in re.findall(r'^rpcCall\((\w+)\)\n\tArgTypes:\[\n(.*?)\t\]', log, re.M | re.S):
        found = [tuple(map(int, t)) for t in re.findall(r'is_input:(\d), is_output:(\d), is_array:(\d), type:(\d)', types)]
        check((name, found), (name, PROTOCOL[name]))
        seen.add(name)
    check(seen, set(PROTOCOL))


def remote_access(e):
    put(e.mnt(0, 'direct'), b'one')
    fd1 = op(e.mnt(0, 'direct'), os.O_RDWR)
    fd2 = op(e.mnt(1, 'direct'), os.O_RDWR)
    os.pwrite(fd1, b'two', 0)
    check(os.pread(fd2, 3, 0), b'two')
    os.close(fd1)
    os.close(fd2)
    check(os.listdir(e.path('cache0')), [])


# ---------------------------------------------------------------- A3 only
def open_twice(e):
    fd = op(e.mnt(0, 'twice'), os.O_CREAT | os.O_RDWR)
    check(error_of(op, e.mnt(0, 'twice'), os.O_RDONLY, retry=False), 'EMFILE')
    os.close(fd)
    os.close(op(e.mnt(0, 'twice'), os.O_RDONLY))


def second_writer(e):
    put(e.mnt(0, 'writer'), b'base')
    fd = op(e.mnt(0, 'writer'), os.O_RDWR)
    check(error_of(op, e.mnt(1, 'writer'), os.O_WRONLY), 'EACCES')
    check(error_of(os.truncate, e.mnt(1, 'writer'), 0), 'EACCES')
    check(get(e.mnt(1, 'writer')), b'base')
    reader = op(e.mnt(1, 'writer'), os.O_RDONLY)
    check(error_of(op, e.mnt(1, 'writer'), os.O_WRONLY, retry=False), 'EMFILE')
    os.close(reader)
    os.close(fd)
    check(wait_for(lambda: error_of(op, e.mnt(1, 'writer'), os.O_WRONLY) == 'no error'), True)


def concurrent_readers(e):
    put(e.mnt(0, 'readers'), b'shared')
    fds = [op(e.mnt(i, 'readers'), os.O_RDONLY) for i in (0, 1)]
    check([os.pread(fd, 6, 0) for fd in fds], [b'shared'] * 2)
    for fd in fds:
        os.close(fd)


def read_only_changes(e):
    put(e.mnt(0, 'ro'), b'data')
    fd = op(e.mnt(0, 'ro'), os.O_RDONLY)
    check(error_of(os.truncate, e.mnt(0, 'ro'), 1), 'EMFILE')
    check(error_of(os.utime, e.mnt(0, 'ro')), 'EMFILE')
    check(error_of(os.fsync, fd), 'EMFILE')
    os.close(fd)
    check(read_file(e.srv('ro')), b'data')


def freshness(e):
    put(e.mnt(0, 'fresh'), b'old')
    fd = op(e.mnt(1, 'fresh'), os.O_RDONLY)
    put(e.mnt(0, 'fresh'), b'new')
    check(wait_for(lambda: read_file(e.srv('fresh')) == b'new', 1), True)
    before = len(e.rpc_calls(1))
    check(os.pread(fd, 3, 0), b'old')
    check(len(e.rpc_calls(1)), before)
    time.sleep(LONG_INTERVAL + 0.3)
    check(os.pread(fd, 3, 0), b'new')
    time.sleep(LONG_INTERVAL + 0.3)
    before = len(e.rpc_calls(1))
    check(os.pread(fd, 3, 0), b'new')
    check(e.rpc_calls(1)[before:], ['getattr'])
    os.close(fd)


def write_mode_stat(e):
    fd = op(e.mnt(0, 'local'), os.O_CREAT | os.O_RDWR)
    os.write(fd, b'local change')
    time.sleep(EXPIRED)
    before = len(e.rpc_calls(0))
    check(os.fstat(fd).st_size, 12)
    check(os.pread(fd, 20, 0), b'local change')
    check(len(e.rpc_calls(0)), before)
    check(read_file(e.srv('local')), b'')
    os.close(fd)


def periodic_upload(e):
    fd = op(e.mnt(0, 'periodic'), os.O_CREAT | os.O_RDWR)
    os.pwrite(fd, b'1', 0)
    check(read_file(e.srv('periodic')), b'')
    time.sleep(EXPIRED)
    os.pwrite(fd, b'2', 1)
    check(read_file(e.srv('periodic')), b'12')
    check(os.stat(e.srv('periodic')).st_mtime_ns, os.fstat(fd).st_mtime_ns)
    os.pwrite(fd, b'3', 2)
    check(read_file(e.srv('periodic')), b'12')
    os.close(fd)
    check(wait_for(lambda: read_file(e.srv('periodic')) == b'123'), True)
    check(read_file(e.path('cache0', 'periodic')), b'123')


def fsync_validates(e):
    fd = op(e.mnt(0, 'validated'), os.O_CREAT | os.O_RDWR)
    time.sleep(EXPIRED)
    os.pwrite(fd, b'1', 0)
    os.fsync(fd)
    os.pwrite(fd, b'2', 1)
    check(read_file(e.srv('validated')), b'1')
    os.close(fd)
    check(wait_for(lambda: read_file(e.srv('validated')) == b'12'), True)


def failed_refresh(e):
    put(e.mnt(0, 'vanish'), b'kept')
    fd = op(e.mnt(1, 'vanish'), os.O_RDONLY)
    wait_for(lambda: error_of(op, e.mnt(0, 'vanish'), os.O_RDONLY) == 'no error')
    os.remove(e.srv('vanish'))
    time.sleep(EXPIRED)
    check(error_of(os.pread, fd, 4, 0), 'ENOENT')
    check(read_file(e.path('cache1', 'vanish')), b'kept')
    os.close(fd)


def failed_upload(e):
    fd = op(e.mnt(0, 'big'), os.O_CREAT | os.O_RDWR)
    os.pwrite(fd, b'x' * 120000, 0)
    check(error_of(os.fsync, fd) in ('EFBIG', 'EIO'), True)
    time.sleep(EXPIRED)
    check(error_of(os.pwrite, fd, b'y', 0) in ('EFBIG', 'EIO'), True)
    os.close(fd)
    check(wait_for(lambda: error_of(op, e.mnt(0, 'big'), os.O_WRONLY) == 'no error'), True)


# Client 0 rewrites the file with one letter and flushes it; client 1 has interval 0 and must never see two letters.
def atomic(e, seconds=8):
    size = 100000
    put(e.mnt(0, 'atomic'), b'A' * size)
    stop = time.time() + seconds
    uploads = []

    def writer():
        fd = op(e.mnt(0, 'atomic'), os.O_WRONLY)
        while time.time() < stop:
            os.pwrite(fd, (b'B' if len(uploads) % 2 == 0 else b'A') * size, 0)
            os.fsync(fd)
            uploads.append(1)
        os.close(fd)

    thread = threading.Thread(target=writer)
    thread.start()
    fd = op(e.mnt(1, 'atomic'), os.O_RDONLY)
    reads = mixed = changes = 0
    last = None
    while time.time() < stop:
        data = os.pread(fd, size, 0)
        reads += 1
        mixed += len(data) != size or len(set(data)) != 1
        changes += data[:1] != last
        last = data[:1]
    os.close(fd)
    thread.join()
    check(mixed, 0)
    check(changes > 3, True)
    return '0 mixed reads of %d, %d uploads, letter changed %d times' % (reads, len(uploads), changes)


# Two clients open one file for writing in a loop. A counter shows whether both ever hold it.
def writer_race(e, seconds=5):
    put(e.mnt(0, 'race'), b'0')
    stop = time.time() + seconds
    holders, lock, opens, both = set(), threading.Lock(), [0, 0], []

    def run(i):
        while time.time() < stop:
            try:
                fd = os.open(e.mnt(i, 'race'), os.O_RDWR)
            except OSError as err:
                check(err.errno in (errno.EACCES, errno.EMFILE), True)
                time.sleep(random.random() / 200)
                continue
            with lock:
                holders.add(i)
                opens[i] += 1
                if len(holders) > 1:
                    both.append(1)
            with lock:
                holders.discard(i)
            os.close(fd)
            time.sleep(random.random() / 50)

    with ThreadPoolExecutor(2) as pool:
        list(pool.map(run, (0, 1)))
    check(len(both), 0)
    check(min(opens) > 0, True)
    return 'never two at once; %d and %d opens' % tuple(opens)


COMMON = [mount_root, write_read, reopen, empty_file, large_file, exact_chunks, append, exclusive_create, missing_file,
          offsets, truncate_utime, fsync, permissions, subdirectory]
# Every group has its own server and clients: (cache intervals, server file limit, tests).
GROUPS = {
    'A2': [((5, 5), None, COMMON + [remote_access]), ((5,), None, [protocol])],
    'A3': [((INTERVAL, INTERVAL), None, COMMON[:5]), ((INTERVAL, INTERVAL), None, COMMON[5:10]),
           ((INTERVAL, INTERVAL), None, COMMON[10:]),
           ((INTERVAL, INTERVAL), None, [open_twice, second_writer, concurrent_readers, read_only_changes]),
           ((INTERVAL, LONG_INTERVAL), None, [freshness]),
           ((INTERVAL,), None, [write_mode_stat, periodic_upload]),
           ((INTERVAL, INTERVAL), None, [fsync_validates, failed_refresh]),
           ((INTERVAL,), 100000, [failed_upload]),
           ((INTERVAL, 0), None, [atomic]),
           ((INTERVAL, INTERVAL), None, [writer_race])],
}


def run_group(group, bin_dir, preload):
    intervals, file_limit, tests = group
    env = Env(bin_dir, intervals, preload, file_limit)
    rows = []
    try:
        for test in tests:
            start = time.time()
            try:
                note, passed = test(env) or 'as expected', True
            except (AssertionError, OSError) as err:
                note, passed = '%s: %s' % (type(err).__name__, err), False
            rows.append({'test': test.__name__, 'clients': len(intervals), 'intervals': list(intervals),
                         'observed': note, 'passed': passed, 'seconds': round(time.time() - start, 2)})
    finally:
        problems = env.close()
    rows.append({'test': 'clean_stop(%s)' % tests[0].__name__, 'clients': len(intervals), 'intervals': list(intervals),
                 'observed': '; '.join(problems) or 'as expected', 'passed': not problems, 'seconds': 0})
    return rows


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('part', choices=GROUPS)
    parser.add_argument('bin_dir')
    parser.add_argument('--preload')
    parser.add_argument('--json')
    args = parser.parse_args()
    with ThreadPoolExecutor(len(GROUPS[args.part])) as pool:
        futures = [pool.submit(run_group, g, os.path.abspath(args.bin_dir), args.preload) for g in GROUPS[args.part]]
        rows = [row for f in futures for row in f.result()]
    for row in rows:
        print('%-4s %-28s %6.2fs  %s' % ('ok' if row['passed'] else 'FAIL', row['test'], row['seconds'], row['observed']))
    print('%d of %d passed' % (sum(r['passed'] for r in rows), len(rows)))
    if args.json:
        with open(args.json, 'w') as f:
            json.dump(rows, f, indent=1)
    sys.exit(not all(r['passed'] for r in rows))
