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

---

## Testing in action: server and client on two systems

The three setups below each run the server on one Linux system and the client on another, all on one PC. They are independent of each other, so any one of them is enough. Setup 1 also lists alternatives to WSL, for Linux and macOS as well:

| Setup | Server and client share | Extra step |
|---|---|---|
| 1. Two WSL (Windows Subsystem for Linux) distros | the network, but not the file system | none |
| 2. Two Alpine containers on Docker | nothing, each has its own address | one symbol in the course libraries is renamed |
| 3. Two Ubuntu containers on Docker | nothing, each has its own address | none |

What holds for all three:

- The starter files listed under [Starter code](#starter-code) must be in **A2** and **A3**. The two **.a** libraries are built for x86-64, so the PC has to be x86-64 as well.
- The commands use **A3**. For A2, replace **A3** by **A2** in the paths.
- The PowerShell commands are run in the root directory of this repository. Those for Docker work unchanged in a Linux or macOS shell.
- The client refuses to run as root, so it is started by an ordinary user.
- **Never run ls in the mount directory, and do not use tab completion there.** The course library does not implement directory listing, and the client crashes on it. Files are opened by their name instead. After such a crash, every access gives "Transport endpoint is not connected" ("Socket not connected" on Alpine); **fusermount -u** on the mount directory and a new start of the client solve it. Deleting, renaming and making directories are not implemented either, but only give an error.

---

### 1. Two WSL distros

**Create the distros.** In PowerShell; each command asks for a new user name and password and then opens a shell, which is left with **exit**. The **--name** option needs a recent WSL (**wsl --update**).

```powershell
wsl --install Ubuntu-24.04 --name watdfs-server
wsl --install Ubuntu-24.04 --name watdfs-client
```

**Build, in both distros.** Open one PowerShell window per distro, with **wsl -d watdfs-server** in the first and **wsl -d watdfs-client** in the second. The shell starts in the directory of the repository. Then run in each:

```bash
sudo apt update
sudo apt install -y g++ make pkg-config libfuse-dev fuse3 python3
mkdir -p ~/watdfs
cp -r A2 A3 tests ~/watdfs/
cd ~/watdfs
make -C A2 clean all
make -C A3 clean all
```

**Start the server**, in **watdfs-server**:

```bash
mkdir -p /tmp/watdfs/server
cd ~/watdfs/A3
./watdfs_server /tmp/watdfs/server 2> /tmp/watdfs/server.log
```

It prints two lines, **export SERVER_ADDRESS=...** and **export SERVER_PORT=...**, and keeps running. The port is a different one at every start.

**Start the client**, in **watdfs-client**. All WSL distros share one network, so the server is reached at **localhost**:

```bash
export SERVER_ADDRESS=localhost
export SERVER_PORT=<port printed by the server>
export CACHE_INTERVAL_SEC=5
mkdir -p /tmp/watdfs/cache /tmp/watdfs/mount
cd ~/watdfs/A3
./watdfs_client -s -f -o direct_io /tmp/watdfs/cache /tmp/watdfs/mount 2> /tmp/watdfs/client.log
```

It prints nothing and keeps running. If it returns at once, the reason is in **client.log**.

**Use it**, in a third window with **wsl -d watdfs-client**:

```bash
echo "hello from the client" > /tmp/watdfs/mount/myfile.txt
cat /tmp/watdfs/mount/myfile.txt
stat /tmp/watdfs/mount/myfile.txt
ls -l /tmp/watdfs/cache
```

The cache holds a copy of **myfile.txt** with A3. A2 never writes to it, so a file seen there with A2 is left over from an earlier A3 run. The file has to be on the server too, which PowerShell can show:

```powershell
wsl -d watdfs-server -- cat /tmp/watdfs/server/myfile.txt
```

**Run the test suites**, in **watdfs-client**. They start their own servers and clients, and take less than a minute each:

```bash
python3 ~/watdfs/tests/run_tests.py A2 ~/watdfs/A2
python3 ~/watdfs/tests/run_tests.py A3 ~/watdfs/A3
```

The last lines are **18 of 18 passed** for A2 and **36 of 36 passed** for A3: the 16 and 26 tests, plus a check after each group of tests that all processes stopped cleanly.

**Stop.** Unmount in **watdfs-client**, which also ends the client, and stop the server with Ctrl+C:

```bash
fusermount -u /tmp/watdfs/mount
```

**Clean up**, in PowerShell. This deletes both distros with everything in them:

```powershell
wsl --unregister watdfs-client
wsl --unregister watdfs-server
```

#### Alternatives to WSL: Multipass, LXD, Lima, VMware and VirtualBox

WSL exists only on Windows. The same test can be done with two virtual machines (VMs) or system containers from one of these tools:

| Tool | Runs on | What it gives | Address of the server |
|---|---|---|---|
| Multipass | Windows, macOS, Linux | two Ubuntu VMs from the command line | its IP address |
| LXD | Linux | two Ubuntu system containers, the lightest option | **watdfs-server** |
| Lima | macOS, Linux | two Ubuntu VMs from the command line | **lima-watdfs-server.internal** |
| VMware Workstation or Fusion | Windows, Linux, macOS | two VMs installed by hand | its IP address |
| VirtualBox | Windows, Linux, macOS | two VMs installed by hand | its IP address |

Unlike two WSL distros, these systems also have separate network addresses, so the RPCs really go from one system to the other. On a Mac with Apple silicon only Lima is an option, because the course libraries need an x86-64 system and Lima can emulate one.

Only creating the systems, opening a shell and cleaning up are different, and are given below. **Everything in between is the same as above for WSL**, from the build to the test suites, with two changes:

- **SERVER_ADDRESS** is the address from the table instead of **localhost**. An IP address is shown by **hostname -I** on the server.
- The file on the server is shown by running **cat /tmp/watdfs/server/myfile.txt** in a shell on the server.

The commands below are run in the root directory of this repository. With LXD, the whole test was run and passes. For Multipass 1.17 and Lima 2.3 only the options of the commands were checked, and the steps for VMware and VirtualBox have not been tried.

**Multipass.** The files are copied to the home directory of each VM, which is also where the shell starts:

```bash
multipass launch 24.04 --name watdfs-server --cpus 2 --memory 2G --disk 10G
multipass launch 24.04 --name watdfs-client --cpus 2 --memory 2G --disk 10G
multipass transfer -r A2 A3 tests watdfs-server:.
multipass transfer -r A2 A3 tests watdfs-client:.
```

A shell is opened with **multipass shell watdfs-server** and **multipass shell watdfs-client**. To clean up:

```bash
multipass delete --purge watdfs-client watdfs-server
```

**LXD.** The repository is made visible in both containers as **/src**, read-only:

```bash
sudo snap install lxd
sudo lxd init --minimal
for side in server client; do
  sudo lxc launch ubuntu:24.04 watdfs-$side
  sudo lxc config device add watdfs-$side src disk source="$PWD" path=/src readonly=true
done
```

A shell is opened with **sudo lxc exec watdfs-server -- su - ubuntu**, and the same for **watdfs-client**. Before the build, go to the files with **cd /src**. To clean up:

```bash
sudo lxc delete --force watdfs-client watdfs-server
```

**Lima** (version 2). The network **lima:user-v2** is what lets the two VMs reach each other. On Apple silicon, add **--arch=x86_64**; this needs QEMU and is slow:

```bash
limactl start -y --name=watdfs-server --network=lima:user-v2 template:ubuntu-24.04
limactl start -y --name=watdfs-client --network=lima:user-v2 template:ubuntu-24.04
```

A shell is opened with **limactl shell watdfs-server** and **limactl shell watdfs-client**. Lima shows the home directory of the computer in the VM, read-only, so if the repository is somewhere in there, the shell starts in it. To clean up:

```bash
limactl delete --force watdfs-client watdfs-server
```

**VMware and VirtualBox.** These need a VM that is installed by hand and then cloned:

1. Create a VM named **watdfs-server** with 2 processors, 2 GB of memory and a disk of 15 GB.
2. Set up its network, before the installation. In VMware, the default (NAT, Network Address Translation) is fine. In VirtualBox, the default NAT gives every VM a network of its own, so the two cannot reach each other: keep it as adapter 1 for the internet, and add a **host-only** network as adapter 2.
3. Install Ubuntu Server 24.04 from its ISO image, and select **Install OpenSSH server** on the way.
4. Shut it down, and make a full clone of it named **watdfs-client**, with new MAC addresses. Start only the clone and give it an identity of its own; otherwise both VMs can get the same IP address:

   ```bash
   sudo hostnamectl set-hostname watdfs-client
   sudo truncate -s 0 /etc/machine-id
   sudo reboot
   ```

5. Start **watdfs-server** too, and look up the address of each VM with **hostname -I**. VirtualBox shows two; the right one is that of the host-only network, usually **192.168.56.x**, and not **10.0.2.15**.
6. Copy the files to the home directory of each VM, from the computer itself:

   ```bash
   scp -r A2 A3 tests <user>@<address of the VM>:
   ```

A shell is opened in the window of the VM, or with **ssh \<user>@\<address of the VM>**. To clean up, delete both VMs in the program. A bridged network would work as well, but the server has no access control: everybody on the same local network could then read and change the files in its directory.

---

### 2. Two Alpine containers on Docker

Alpine uses the C library musl, while the course libraries were built for glibc. They need one function that musl does not offer to the linker, **fopen64**. On musl it is the same as **fopen**, so renaming it with **objcopy** is enough. This is done on the copies in the containers; the files of the repository do not change.

**Create the containers**, in PowerShell with Docker Desktop running. Only the client needs the FUSE device and the right to mount:

```powershell
docker network create watdfs-alpine
docker run -dit --name watdfs-alpine-server --hostname watdfs-alpine-server --network watdfs-alpine -v "${PWD}:/src:ro" alpine:3.22
docker run -dit --name watdfs-alpine-client --hostname watdfs-alpine-client --network watdfs-alpine --device /dev/fuse --cap-add SYS_ADMIN --security-opt apparmor=unconfined -v "${PWD}:/src:ro" alpine:3.22
```

**Build, in both containers.** Open a root shell with **docker exec -it watdfs-alpine-server sh**, run the commands below, leave it with **exit**, and do the same for **watdfs-alpine-client**:

```sh
apk add g++ make pkgconf fuse fuse-dev python3
mkdir /work
cp -r /src/A2 /src/A3 /src/tests /work/
cd /work
for part in A2 A3; do
  objcopy --redefine-sym fopen64=fopen $part/librpc.a
  objcopy --redefine-sym fopen64=fopen $part/libwatdfsmain.a
  make -C $part clean all
done
adduser -D watdfs
chown -R watdfs /work
```

**Start the server.** Open a shell as the ordinary user, with **docker exec -it -u watdfs -w /work/A3 watdfs-alpine-server sh**:

```sh
mkdir -p /tmp/watdfs/server
./watdfs_server /tmp/watdfs/server 2> /tmp/watdfs/server.log
```

It prints the address, which is the name of the container, and the port.

**Start the client**, in a second window with **docker exec -it -u watdfs -w /work/A3 watdfs-alpine-client sh**:

```sh
export SERVER_ADDRESS=watdfs-alpine-server
export SERVER_PORT=<port printed by the server>
export CACHE_INTERVAL_SEC=5
mkdir -p /tmp/watdfs/cache /tmp/watdfs/mount
./watdfs_client -s -f -o direct_io /tmp/watdfs/cache /tmp/watdfs/mount 2> /tmp/watdfs/client.log
```

**Use it**, in a third window with the same **docker exec** command as for the client:

```sh
echo "hello from the client" > /tmp/watdfs/mount/myfile.txt
cat /tmp/watdfs/mount/myfile.txt
stat /tmp/watdfs/mount/myfile.txt
ls -l /tmp/watdfs/cache
```

The file on the server, from PowerShell:

```powershell
docker exec watdfs-alpine-server cat /tmp/watdfs/server/myfile.txt
```

**Run the test suites**, in the third window. The expected last lines are again **18 of 18 passed** and **36 of 36 passed**:

```sh
python3 /work/tests/run_tests.py A2 /work/A2
python3 /work/tests/run_tests.py A3 /work/A3
```

**Stop.** Unmount in the third window, and stop the server with Ctrl+C:

```sh
fusermount -u /tmp/watdfs/mount
```

**Clean up**, in PowerShell:

```powershell
docker rm -f watdfs-alpine-client watdfs-alpine-server
docker network rm watdfs-alpine
```

---

### 3. Two Ubuntu containers on Docker

The same as with Alpine, except for the packages, the way to add a user, and that the course libraries are used as they are.

**Create the containers**, in PowerShell with Docker Desktop running:

```powershell
docker network create watdfs-ubuntu
docker run -dit --name watdfs-ubuntu-server --hostname watdfs-ubuntu-server --network watdfs-ubuntu -v "${PWD}:/src:ro" ubuntu:24.04
docker run -dit --name watdfs-ubuntu-client --hostname watdfs-ubuntu-client --network watdfs-ubuntu --device /dev/fuse --cap-add SYS_ADMIN --security-opt apparmor=unconfined -v "${PWD}:/src:ro" ubuntu:24.04
```

**Build, in both containers.** Open a root shell with **docker exec -it watdfs-ubuntu-server bash**, run the commands below, leave it with **exit**, and do the same for **watdfs-ubuntu-client**:

```bash
export DEBIAN_FRONTEND=noninteractive   # otherwise the installation can swallow the pasted lines after it
apt-get update
apt-get install -y --no-install-recommends g++ make pkg-config libfuse-dev fuse3 python3
mkdir /work
cp -r /src/A2 /src/A3 /src/tests /work/
cd /work
make -C A2 clean all
make -C A3 clean all
useradd -m watdfs
chown -R watdfs /work
```

**Start the server.** Open a shell as the ordinary user, with **docker exec -it -u watdfs -w /work/A3 watdfs-ubuntu-server bash**:

```bash
mkdir -p /tmp/watdfs/server
./watdfs_server /tmp/watdfs/server 2> /tmp/watdfs/server.log
```

**Start the client**, in a second window with **docker exec -it -u watdfs -w /work/A3 watdfs-ubuntu-client bash**:

```bash
export SERVER_ADDRESS=watdfs-ubuntu-server
export SERVER_PORT=<port printed by the server>
export CACHE_INTERVAL_SEC=5
mkdir -p /tmp/watdfs/cache /tmp/watdfs/mount
./watdfs_client -s -f -o direct_io /tmp/watdfs/cache /tmp/watdfs/mount 2> /tmp/watdfs/client.log
```

**Use it**, in a third window with the same **docker exec** command as for the client:

```bash
echo "hello from the client" > /tmp/watdfs/mount/myfile.txt
cat /tmp/watdfs/mount/myfile.txt
stat /tmp/watdfs/mount/myfile.txt
ls -l /tmp/watdfs/cache
```

The file on the server, from PowerShell:

```powershell
docker exec watdfs-ubuntu-server cat /tmp/watdfs/server/myfile.txt
```

**Run the test suites**, in the third window, with the same expected last lines:

```bash
python3 /work/tests/run_tests.py A2 /work/A2
python3 /work/tests/run_tests.py A3 /work/A3
```

**Stop.** Unmount in the third window, and stop the server with Ctrl+C:

```bash
fusermount -u /tmp/watdfs/mount
```

**Clean up**, in PowerShell:

```powershell
docker rm -f watdfs-ubuntu-client watdfs-ubuntu-server
docker network rm watdfs-ubuntu
```

---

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
