# WatDFS: a distributed file system with FUSE and RPC

WatDFS is a small distributed file system written in C++. A client mounts a directory through FUSE (Filesystem in Userspace), and the file operations made on that directory (such as **open**, **read**, **write**, **getattr**, **truncate**, **fsync** and **utimensat**) are carried out on a remote server through RPC (Remote Procedure Call). It was built in two stages:

- **A2, remote access:** every file operation on the client is forwarded to the server as a single RPC, and the server performs it on its own copy of the file.
- **A3, upload/download with caching:** the client keeps whole files in a local cache. A file is downloaded from the server when it is opened, read and written locally, and uploaded back on **fsync** and **release**, and also after **write**, **truncate** or **utimensat** once the cached copy is no longer fresh. A freshness check, based on the cache interval $t$ and the modification times on the client and the server, decides when a cached copy has to be fetched again. The server uses reader-writer locks so that each download and upload is atomic, and it allows only one writer per file at a time.

## Starter code

This project builds on the starter code of the course CS 454/654 (Distributed Systems) at the University of Waterloo. The starter code, the course libraries and the assignment specification are not part of this repository. To build **A2** or **A3**, the following files from the starter code have to be placed in that directory:

- **rpc.h**, **debug.h**, **rw_lock.h**, **rw_lock.cpp** and **watdfs_client.h**
- **librpc.a** and **libwatdfsmain.a**

## How to build

On Linux, in the **A2** or **A3** directory, with the starter files above in place:

```bash
make clean all
```

This gives **libwatdfs.a**, **watdfs_server** and **watdfs_client**.

## How to run

The server, cache and mount directories must be on a local disk, not in a remotely mounted home directory. Start the server first; it prints the **SERVER_ADDRESS** and **SERVER_PORT** that the client needs:

```bash
mkdir -p /tmp/$USER/server
./watdfs_server /tmp/$USER/server
```

Then start the client in a second terminal, on the same machine or another one:

```bash
export SERVER_ADDRESS=<address printed by the server>
export SERVER_PORT=<port printed by the server>
export CACHE_INTERVAL_SEC=5   # the cache interval t in seconds, any integer >= 0
mkdir -p /tmp/$USER/cache /tmp/$USER/mount
./watdfs_client -s -f -o direct_io /tmp/$USER/cache /tmp/$USER/mount
```

Files in the mount directory now go through WatDFS, for example from a third terminal:

```bash
echo "hello" > /tmp/$USER/mount/myfile.txt
cat /tmp/$USER/mount/myfile.txt
stat /tmp/$USER/mount/myfile.txt
```

A second client on the same machine needs its own cache and mount directories. A mount point that was left behind is removed with **fusermount -u /tmp/$USER/mount**.

## Requirements

A Linux system with **g++** (C++14), **make**, **pkg-config** and the FUSE 2 development files (**libfuse-dev** on Debian and Ubuntu). The tests also need **python3** and **fusermount**, but no Python packages.

## Files

| File | What it is |
|---|---|
| **A2/watdfs_client.cpp** | the client library of the remote access model: one RPC per file operation |
| **A2/watdfs_server.cpp** | its server: the system calls behind the RPCs, without any state |
| **A3/watdfs_client.cpp** | the client library: the FUSE operations, the local cache and the freshness check |
| **A3/watdfs_server.cpp** | the server: the RPC functions, the file locks and the single-writer rule |
| **A2/Makefile**, **A3/Makefile** | build everything; **make zip** packs the code for the hand-in |
| **tests/run_tests.py** | the end-to-end tests: starts real servers and clients and makes system calls in the mount directories |
| **Report/MANUAL.tex**, **Report/MANUAL.pdf** | the system manual of A3, handed in next to the code |
| **results/A2/tests/tests.xlsx**, **results/A3/tests/tests.xlsx** | the record of the tests: steps, expected and observed outcome |

## Tests and results

The tests run against a directory with the built binaries, in about half a minute:

```bash
python3 tests/run_tests.py A2 A2
python3 tests/run_tests.py A3 A3
```

All 16 tests of A2 and all 26 tests of A3 pass, on one Linux machine (Ubuntu under WSL 2). They also pass with the address and undefined-behaviour sanitizers, and with the thread sanitizer on the A3 server. As a control, the atomicity test fails when the locks of the server are switched off. The files in **results** list the steps of each test and the runs. A **getattr** RPC takes about 88 ms on one machine; with TCP_NODELAY (**--preload** loads a library that sets it) it takes 0.2 ms, which gives the stress tests more rounds.

## Objections to any file

If anybody objects to the presence of any of the files inside this repository, please contact me at amomen [at] gmail [dot] com, or through the email address on my GitHub profile ([github.com/amomen9](https://github.com/amomen9)), and I will remove them.
