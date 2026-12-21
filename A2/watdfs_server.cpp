// 
// Starter code for CS 454/654
// You SHOULD change this file
//

#include "rpc.h"
#include "debug.h"
INIT_LOG

#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <errno.h>
#include <cstring>
#include <cstdlib>

#include <iostream>
#include <fcntl.h> //for use the "open" sys call (from its man page)
#include <fuse.h>
#include "rw_lock.h"
#include <map>
#include <string>
#include "watdfs_server.h"
using namespace std;

// Global state server_persist_dir.
char* server_persist_dir = nullptr;

// Important: the server needs to handle multiple concurrent client requests.
// You have to be careful in handling global variables, especially for updating them.
// Hint: use locks before you update any global variable.
//---------------------------------------------------------------------------------------ADDED
rw_lock_t lock;

struct fileInfo {
    rw_lock_t* lock;
    int file_mode;
    int fh;
};


map<string, struct fileInfo > openFiles; //the first element is file path and second is fileInfo

//---------------------------------------------------------------------------------------ADDED

bool is_file_open(char* short_path) {
    string str_path(short_path);

    if (openFiles.find(str_path) != openFiles.end()) {
        if (openFiles[str_path].file_mode > 0)
            return true;
    }
    return false;
}

bool is_file_descriptor_existant_for_write(char* short_path) {
    string str_path(short_path);

    if (openFiles.find(str_path) != openFiles.end()) {
        if (openFiles.find(str_path)->second.fh < 0)
            return 0;
        else
            return 1;
    }
    return 0;
}

bool is_file_open_in_write_mode(char* short_path)
{
	string str_path(short_path);    
    return (openFiles.find(str_path)->second.file_mode == O_WRONLY || openFiles.find(str_path)->second.file_mode == O_RDWR);
    
}


bool client_file_mode_is_write(int open_mode) {    
        return ((open_mode & O_WRONLY) == O_WRONLY || (open_mode & O_RDWR) == O_RDWR);
    
}




// We need to operate on the path relative to the server_persist_dir.
// This function returns a path that appends the given short path to the
// server_persist_dir. The character array is allocated on the heap, therefore
// it should be freed after use.
// Tip: update this function to return a unique_ptr for automatic memory management.
char* get_serv_full_path(char* short_path) {
    int short_path_len = strlen(short_path);
    int dir_len = strlen(server_persist_dir);
    int full_len = dir_len + short_path_len + 1;

    char* full_path = (char*)malloc(full_len);

    // First fill in the directory.
    strcpy(full_path, server_persist_dir);
    // Then append the path.
    strcat(full_path, short_path);
    DLOG("Full path: %s\n", full_path);

    return full_path;
}


//---------------------------------------------------------------------------------------A3
int watdfs_lock(int* argTypes, void** args) {

    DLOG("---starting lock---");
    return 0;
    char* short_path = (char*)args[0];
    rw_lock_mode_t* mode = (rw_lock_mode_t*)args[1];
    int* ret = (int*)args[2];

    char* full_path = get_serv_full_path(short_path);

    // Initially we set the return code to be 0.
    *ret = 0;

    //make system call
    DLOG("relative and full paths to lock are %s     %s\n", short_path, full_path);

    string short_path_str(short_path);
    int sys_ret = 0;
    if (short_path_str != "/") {
        sys_ret = rw_lock_lock(openFiles[short_path_str].lock, *mode); // rw_lock_lock(rw_lock_t *lock, rw_lock_mode_t mode)
    }
    else
    {
        DLOG("---Nothing to lock---");
        sys_ret = 0;
    }
    DLOG("return value for rw_lock_lock is %d\n", sys_ret);

    if (sys_ret < 0) {
        *ret = -errno;
        DLOG("---lock syscall failed---");
    }
    else {
        *ret = 0;
        DLOG("---lock syscall succeed---");
    }

    return 0;
}


int watdfs_unlock(int* argTypes, void** args) {
    DLOG("---starting unlock---");
    return 0;
    char* short_path = (char*)args[0];
    rw_lock_mode_t* mode = (rw_lock_mode_t*)args[1];
    int* ret = (int*)args[2];

    char* full_path = get_serv_full_path(short_path);

    // Initially we set the return code to be 0.
    *ret = 0;
    int sys_ret = 0;
    //make system call
    DLOG("relative and full paths to unlock are %s     %s\n", short_path, full_path);

    string short_path_str(short_path);
    if (short_path_str != "/") {
        sys_ret = rw_lock_unlock(openFiles[short_path_str].lock, *mode); // rw_lock_lock(rw_lock_t *lock, rw_lock_mode_t mode)
    }
    else
    {
        DLOG("---Nothing to unlock---");
        sys_ret = 0;
    }

    DLOG("return value for rw_lock_unlock is %d\n", sys_ret);
    if (sys_ret < 0) {
        *ret = -errno;
        DLOG("---unlock syscall failed---");
    }
    else {
        *ret = 0;
        DLOG("---unlock syscall succeed---");
    }

    return 0;
}



// The server implementation of getattr.
int watdfs_getattr(int* argTypes, void** args) {
    DLOG("---starting getattr syscall---");

    // Get the arguments.
    // The first argument is the path relative to the mountpoint.
    char* short_path = (char*)args[0];
    // The second argument is the stat structure, which should be filled in
    // by this function.
    struct stat* statbuf = (struct stat*)args[1];
    // The third argument is the return code, which should be set be 0 or -errno.
    int* ret;

    // Get the local file name, so we call our helper function which appends
    // the server_persist_dir to the given path.
    char* full_path = get_serv_full_path(short_path);

    // Initially we set the return code to be 0.
    *ret = 0;

    //TODO: Make the stat system call, which is the corresponding system call needed
    // to support getattr. You should use the statbuf as an argument to the stat system call.
    //(void)statbuf; //???????????????
    int sys_ret = 0;
    // Let sys_ret be the return code from the stat system call.
    //int sys_ret = 0; // it's the result of the stat system call (file not found, or it was found!)
//###################ADDED
    DLOG("The full path within server watdfs_getattrib is %s\n",full_path);
    sys_ret = stat(full_path, statbuf); //fill the statbuf with the desired file status located in full_path
    DLOG("The return code of syscall within server watdfs_getattrib is %d\n", sys_ret);

    //###################


    if (sys_ret == -1)
    {
        *ret = 0;
        statbuf->st_atime = (time_t)100000;
        statbuf->st_mtime = (time_t)100000;
        DLOG("---server getattr file exists but -1 \"Operation not permitted\" returned\n---");

    } else if (sys_ret < 0) {
        // If there is an error on the system call, then the return code should
        // be -errno.
        *ret = -errno;
        DLOG("---getattr syscall failed---");
    }
    else {
        *ret = sys_ret;
        args[1] = (void*)statbuf;
        DLOG("---getattr syscall succeeded---");
    }
    args[1] = (void*)(statbuf);
    args[2] = (void*)sys_ret;

    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", sys_ret);
    // The RPC call succeeded, so return 0.
    return *ret;
}







int watdfs_mknod(int* argTypes, void** args) {
    // Called to create a file.
    DLOG("---starting mknod syscall---");
    char* short_path = (char*)args[0];
    mode_t* mode = (mode_t*)args[1]; //it indicate type of the file (regular file, device file, named pipe file, ...)
    //and what permissions it should have (who can read, write, or execute it, ...)
    dev_t* dev = (dev_t*)args[2]; // for special device file, it provide information about that device here.
    int* ret = (int*)args[3]; //return code

    char* full_path = get_serv_full_path(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;
    // sys_ret is the return code from the stat system call
    //int sys_ret = 0;
    int sys_ret = mknod(full_path, *mode, *dev); //system call

    if (sys_ret < 0) {
        // If there is an error on the system call, then the return code should
        // be -errno.
        *ret = -errno;
        DLOG("---mknode syscall failed---");
    }
    else {
        *ret = sys_ret;
        DLOG("---mknod syscall succeed---");
    }


    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);
    return 0;
}




int watdfs_open(int* argTypes, void** args) {
    DLOG("---starting open syscall---");

    char* short_path = (char*)args[0];
    struct fuse_file_info* fi = (struct fuse_file_info*)args[1];
    int* ret = (int*)args[2];
    int return_value = 0;
    char* full_path = get_serv_full_path(short_path);
    string str_path(short_path);
    *ret = 0;

    //-------------------------------------------------------------------------------ADDED
    if (is_file_open_in_write_mode(short_path)) { //writer conflict
        DLOG("---file is already opened in the write mode on the server side---");
        *ret = -EACCES;
        return 0;
    }

    if (!is_file_open(short_path)) {
        //initializes a new lock
        rw_lock_t* lock = new rw_lock_t;
        rw_lock_init(lock);
        openFiles[str_path].lock = lock;
    }

    int sys_ret = open(full_path, fi->flags);

    if (sys_ret < 0) {
        DLOG("---open syscall failed---");
        *ret = -errno;
    }
    else {
            
        
            fi->fh = sys_ret; // pass the opened file desriptor to the fh flag of the fi (fi->fd)
            args[1] = (void*)fi;
            DLOG("---open syscall succeeded! file descriptor is: %d", sys_ret);
            if (client_file_mode_is_write(fi->flags)) {
                openFiles[str_path].file_mode = fi->flags;
            }
    }

    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    return sys_ret;
}





int watdfs_release(int* argTypes, void** args) {  //release fun in FUSE is like calling close on the open file descriptor
    // Called during close, but possibly asynchronously.
    DLOG("---starting release syscall---");

    char* short_path = (char*)args[0]; //path
    struct fuse_file_info* fi = (struct fuse_file_info*)args[1]; //fi
    int* ret = (int*)args[2];//retcode

    char* full_path = get_serv_full_path(short_path);
    string str_path(short_path);


    // Initially we set the return code to be 0.
    *ret = 0;

    //int sys_ret = 0;
    int sys_ret = close(fi->fh); // close the file discriptor

    if (sys_ret < 0) {
        DLOG("---release syscall failed---");
        *ret = -errno;
    }
    else {
	    openFiles.erase(str_path); //remove
        *ret = sys_ret;
        DLOG("---release syscall succeed---");
        if (client_file_mode_is_write(fi->flags)) {
            openFiles[str_path].file_mode = -100;
        }
    }

    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return 0.
    return *ret;
}




// READ AND WRITE DATA
int watdfs_read(int* argTypes, void** args) {
    // Read size amount of data at offset of file into buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("---starting read syscall---");



    char* short_path = (char*)args[0];//path
    char* buf = (char*)args[1]; //buf
    size_t* size = (size_t*)args[2]; //size
    off_t* offset = (off_t*)args[3]; //offset
    struct fuse_file_info* fi = (struct fuse_file_info*)args[4]; //fi
    int* ret = (int*)args[5];//retcode



    char* full_path = get_serv_full_path(short_path);
    string full_path_str(full_path);
    string short_path_str(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;

    int sys_ret = 0;

    if (short_path_str != "/") {
        sys_ret = pread(fi->fh, buf, *size, *offset);
    }
    else
    {
        DLOG("---Nothing to read---");
        sys_ret = 0;
    }


    if (sys_ret < 0) {
        DLOG("---read syscall failed---");
        *ret = -errno;
    }
    else {
        *ret = sys_ret;    //return code should be the number of bytes that we read!

        DLOG("---read syscall succeed---");
    }



    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return the number of read bytes.
    return *ret;
}






int watdfs_write(int* argTypes, void** args) {
    // Write size amount of data at offset of file from buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("---starting write syscall---");

    char* short_path = (char*)args[0];//path
    char* buf = (char*)args[1]; //buf
    size_t* size = (size_t*)args[2]; //size
    off_t* offset = (off_t*)args[3]; //offset
    struct fuse_file_info* fi = (struct fuse_file_info*)args[4]; //fi
    int* ret = (int*)args[5];//retcode

    char* full_path = get_serv_full_path(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;

    //int sys_ret =0;
    int sys_ret = pwrite(fi->fh, buf, *size, *offset);

    if (sys_ret < 0) {
        DLOG("---write syscall failed---");
        *ret = -errno;
    }
    else {
        *ret = sys_ret;
        DLOG("---write syscall succeed---");
    }



    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return the number of write bytes.
    return *ret;
}





int watdfs_truncate(int* argTypes, void** args) {
    // Change the file size to newsize.
    DLOG("---starting truncate syscall---");

    char* short_path = (char*)args[0]; //path
    off_t* newsize = (off_t*)args[1]; //newsize
    int* ret = (int*)args[2];//retcode

    char* full_path = get_serv_full_path(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;

    //int sys_ret = 0;
    int sys_ret = truncate(full_path, *newsize);

    if (sys_ret < 0) {
        DLOG("---truncate syscall failed---");
        *ret = -errno;
    }
    else {
        *ret = sys_ret;
        DLOG("---truncate syscall succeed---");
    }



    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return 0.
    return 0;
}






int watdfs_fsync(int* argTypes, void** args) {
    // Force a flush of file data.
    DLOG("---starting fsync syscall---");

    char* short_path = (char*)args[0]; //path
    struct fuse_file_info* fi = (struct fuse_file_info*)args[1]; //fi
    int* ret = (int*)args[2];//retcode

    char* full_path = get_serv_full_path(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;

    //int sys_ret = 0;
    int sys_ret = fsync(fi->fh); //call fsync for the file descriptor

    if (sys_ret < 0) {
        DLOG("---fsync syscall failed---");
        *ret = -errno;
    }
    else {
        *ret = sys_ret;
        DLOG("---fsync syscall succeed---");
    }


    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return 0.
    return 0;
}



// CHANGE METADATA
int watdfs_utimensat(int* argTypes, void** args) {
    // Change file access and modification times.
    DLOG("---starting utimensat syscall---");

    char* short_path = (char*)args[0]; //path
    DLOG("---short path:%s---",short_path);

    struct timespec* ts = (struct timespec*)args[1]; //ts
    int* ret = (int*)args[2];//retcode

    char* full_path = get_serv_full_path(short_path);



    // Initially we set the return code to be 0.
    *ret = 0;

    //int sys_ret = 0;
    int sys_ret = utimensat(AT_FDCWD, short_path, ts, 0);//int utimensat(int fd, const char *path, const timespec times[2], int flags)

    if (sys_ret < 0) {
        DLOG("---utimensat syscall failed---");
        *ret = -errno;
    }
    else {
        *ret = sys_ret;
        DLOG("---utimensat syscall succeed---");
    }



    // Clean up the full path, it was allocated on the heap.
    free(full_path);

    DLOG("Returning code: %d", *ret);

    // The RPC call succeeded, so return 0.
    return 0;
}







// The main function of the server.
int main(int argc, char* argv[]) {
    // argv[1] should contain the directory where you should store data on the
    // server. If it is not present it is an error, that we cannot recover from.

    if (argc != 2) {
        // In general, you shouldn't print to stderr or stdout, but it may be
        // helpful here for debugging. Important: Make sure you turn off logging
        // prior to submission!
        // See watdfs_client.cpp for more details
        // # ifdef PRINT_ERR
        // std::cerr << "Usage:" << argv[0] << " server_persist_dir";
        // #endif
        return -1;
    }
    // Store the directory in a global variable.
    if (argv[1] != NULL) {
        server_persist_dir = argv[1];
    }
    string spd(server_persist_dir);
    DLOG("Server default directory is %s", server_persist_dir);

    // TODO: Initialize the rpc library by calling `rpcServerInit`.
    // Important: `rpcServerInit` prints the 'export SERVER_ADDRESS' and
    // 'export SERVER_PORT' lines. Make sure you *do not* print anything
    // to *stdout* before calling `rpcServerInit`.
//#########################
    DLOG("Initializing server...");
    int ret_code = rpcServerInit();
    int ret = 0;

    // TODO: If there is an error with `rpcServerInit`, it maybe useful to have
    // debug-printing here, and then you should return.
    if (ret_code < 0) {
        DLOG("there is an error with repServerInt: %d ", ret_code);
        return ret_code;
    }
    else {
        DLOG("repServerInt succeed...");
    }

    // TODO: Register your functions with the RPC library.
    // Note: The braces are used to limit the scope of `argTypes`, so that you can
    // reuse the variable for multiple registrations. Another way could be to
    // remove the braces and use `argTypes0`, `argTypes1`, etc.


//watdfs_getattr
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the statbuf.
        argTypes[1] =
            (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"getattr", argTypes, watdfs_getattr);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_getattr registeration failed --- ");
            return ret;
        }
        DLOG("--- watdfs_getattr registeration succeed ---");
    }


    //watdfs_mknod
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[5];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the mode.
        argTypes[1] =
            (1u << ARG_INPUT) | (ARG_INT << 16u);
        // The third argument is the dev.
        argTypes[2] =
            (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The fourth argument is the retcode.
        argTypes[3] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[4] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"mknod", argTypes, watdfs_mknod);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_mknod registeration failed ---");
            return ret;
        }
        DLOG("--- watdfs_mknod registeration succeed ---");
    }

    //watdfs_open
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the fi.
        argTypes[1] =
            (1u << ARG_INPUT) | (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"open", argTypes, watdfs_open);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_open registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_open registeration succeed ---");
    }

    //watdfs_release
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the fi.
        argTypes[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"release", argTypes, watdfs_release);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_release registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_release registeration succeed ---");
    }


    //watdfs_read
    {
        // There are 6 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[7];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the buf.
        argTypes[1] =
            (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the size.
        argTypes[2] = (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The forth argument is the offset
        argTypes[3] = (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The fifth argument is the fi
        argTypes[4] = (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The sixth argument is the retcode
        argTypes[5] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[6] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"read", argTypes, watdfs_read);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_read registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_read registeration succeed ---");
    }


    //watdfs_write
    {
        // There are 6 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[7];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the buf.
        argTypes[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the size.
        argTypes[2] = (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The forth argument is the offset
        argTypes[3] = (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The fifth argument is the fi
        argTypes[4] = (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The sixth argument is the retcode
        argTypes[5] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[6] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"write", argTypes, watdfs_write);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_write registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_write registeration succeed ---");
    }


    //watdfs_truncate
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the fi.
        argTypes[1] =
            (1u << ARG_INPUT) | (ARG_LONG << 16u);
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"truncate", argTypes, watdfs_truncate);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_truncate registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_truncate registeration succeed ---");
    }



    //watdfs_fsync
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the fi.
        argTypes[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"fsync", argTypes, watdfs_fsync);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_fsync registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_fsync registeration succeed ---");
    }


    //watdfs_utimensat
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the ts.
        argTypes[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"utimensat", argTypes, watdfs_utimensat);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_utimensat registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_utimensat registeration succeed ---");
    }


    //watdfs_lock
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the mode.
        argTypes[1] =
            (1u << ARG_INPUT) | (ARG_INT << 16u);
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"lock", argTypes, watdfs_lock);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_lock registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_lock registeration succeed ---");
    }

    //watdfs_unlock
    {
        // There are 3 args for the function (see watdfs_client.cpp for more
        // detail).
        int argTypes[4];
        // First is the path.
        argTypes[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | 1u;
        // The second argument is the mode.
        argTypes[1] =
            (1u << ARG_INPUT) | (ARG_INT << 16u);
        // The third argument is the retcode.
        argTypes[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u);
        // Finally we fill in the null terminator.
        argTypes[3] = 0;

        // We need to register the function with the types and the name.
        ret = rpcRegister((char*)"unlock", argTypes, watdfs_unlock);
        if (ret < 0) {
            // It may be useful to have debug-printing here.
            DLOG("--- watdfs_unlock registeration failed ---");
            return ret;
        }

        DLOG("--- watdfs_unlock registeration succeed ---");
    }




    // TODO: Hand over control to the RPC library by calling `rpcExecute`.
    // Start the RPC server
    ret_code = rpcExecute();

    if (ret_code < 0) {
        DLOG("--- rpcExecute failed: %d ---", ret_code);
    }


    for (map<string, struct fileInfo>::iterator it = openFiles.begin(); it != openFiles.end(); it++) {
        rw_lock_destroy(it->second.lock);
    }




    // rpcExecute could fail, so you may want to have debug-printing here, and
    // then you should return.
    return ret;
}




