# WatDFS: a distributed file system with FUSE and RPC

WatDFS is a small distributed file system written in C++. A client mounts a directory through FUSE (Filesystem in Userspace), and the file operations made on that directory (such as **open**, **read**, **write**, **getattr**, **truncate**, **fsync** and **utimensat**) are carried out on a remote server through RPC (Remote Procedure Call). It was built in two stages:

- **A2, remote access:** every file operation on the client is forwarded to the server as a single RPC, and the server performs it on its own copy of the file.
- **A3, upload/download with caching:** the client keeps whole files in a local cache. A file is downloaded from the server when it is opened, read and written locally, and uploaded back on **fsync** and **release**, and also after **write**, **truncate** or **utimensat** once the cached copy is no longer fresh. A freshness check, based on the cache interval $t$ and the modification times on the client and the server, decides when a cached copy has to be fetched again. The server uses reader-writer locks so that each download and upload is atomic, and it allows only one writer per file at a time.

## Starter code

This project builds on the starter code of the course CS 454/654 (Distributed Systems) at the University of Waterloo. The starter code, the course libraries and the assignment specification are not part of this repository. To build **A3**, the following files from the starter code have to be placed in the **A3** directory:

- **rpc.h**, **debug.h**, **rw_lock.h**, **rw_lock.cpp** and **watdfs_client.h**
- **librpc.a** and **libwatdfsmain.a**

The **A2** directory holds the unchanged starter code locally, so it is not tracked here either.

## Objections to any file

If anybody objects to the presence of any of the files inside this repository, please contact me at amomen [at] gmail [dot] com, or through the email address on my GitHub profile ([github.com/amomen9](https://github.com/amomen9)), and I will remove them.
