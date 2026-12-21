# WatDFS: a distributed file system with FUSE and RPC

WatDFS is a small distributed file system written in C++. A client mounts a directory through FUSE (Filesystem in Userspace), and the file operations made on that directory (such as **open**, **read**, **write**, **getattr**, **truncate**, **fsync** and **utimensat**) are carried out on a remote server through RPC (Remote Procedure Call). It was built in two stages:

- **A2, remote access:** every file operation on the client is forwarded to the server as a single RPC, and the server performs it on its own copy of the file.
- **A3, upload/download with caching:** the client keeps whole files in a local cache. A file is downloaded from the server when it is opened, read and written locally, and uploaded back on **fsync** and **release**, and also after **write**, **truncate** or **utimensat** once the cached copy is no longer fresh. A freshness check, based on the cache interval $t$ and the modification times on the client and the server, decides when a cached copy has to be fetched again. The server uses reader-writer locks so that each download and upload is atomic, and it allows only one writer per file at a time.

## Starter code

This project builds on the starter code of the course CS 454/654 (Distributed Systems) at the University of Waterloo. The starter code, the course libraries and the assignment specification are not part of this repository. To build **A3**, the following files from the starter code have to be placed in the **A3** directory:

- **rpc.h**, **debug.h**, **rw_lock.h**, **rw_lock.cpp** and **watdfs_client.h**
- **librpc.a** and **libwatdfsmain.a**

The **A2** directory holds the unchanged starter code locally, so it is not tracked here either.

## How to build

On Linux, in the **A3** directory, with the starter files above in place:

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

A Linux system with **g++** (C++14), **make**, **pkg-config** and the FUSE 2 development files (**libfuse-dev** on Debian and Ubuntu). No Python packages are needed.

## Files

| File | What it is |
|---|---|
| **A3/watdfs_client.cpp** | the client library: the FUSE operations, the local cache and the freshness check |
| **A3/watdfs_server.cpp** | the server: the RPC functions, the file locks and the single-writer rule |
| **A3/Makefile** | builds everything; **make zip** packs the code for the hand-in |
| **Report/MANUAL.tex** | the system manual of A3, handed in as **MANUAL.pdf** next to the code |
| **results/A3/tests/tests.xlsx** | the record of the tests: steps, expected and observed outcome |

## Results

**results/A3/tests/tests.xlsx** lists 19 end-to-end tests with their steps and outcome, and the error codes that the code returns itself. They ran with one server and three clients on one Linux machine (Ubuntu under WSL 2), and all of them passed. Most runs used TCP_NODELAY, because each RPC otherwise takes about 44 ms on one machine; the tests of single file operations and of failures also passed without it.

## Objections to any file

If anybody objects to the presence of any of the files inside this repository, please contact me at amomen [at] gmail [dot] com, or through the email address on my GitHub profile ([github.com/amomen9](https://github.com/amomen9)), and I will remove them.
