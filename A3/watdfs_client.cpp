//
// Starter code for CS 454/654
// You SHOULD change this file
//

#include "watdfs_client.h"
#include "debug.h"
#include <sys/stat.h>
#include <sys/types.h>
#include "rw_lock.h"
INIT_LOG

#include "rpc.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

using namespace std;

// track descriptors, open mode and last validation time of each open file
struct fileInfo{
    int open_mode;
    int fh; //client file handle
    struct fuse_file_info server_info; //server file handle, only used by a writer
    double Tc; //time that cache entry was last validated by the client, in seconds
};

struct globalUserdata {
    string path_to_cache;
    time_t cache_interval;
    map<string, struct fileInfo > openFiles; //only the open files: the first element is the path given by FUSE and second is fileInfo
};


string get_cli_full_path(void *userdata, const char *path) {
    struct globalUserdata *gu = (struct globalUserdata*) userdata;
    return gu->path_to_cache + path;
}


// Returns the entry of an open file, or nullptr if the file is not open on this client.
struct fileInfo *get_open_file(void *userdata, const char *path) {
    struct globalUserdata *gu = (struct globalUserdata*) userdata;
    map<string, struct fileInfo >::iterator it = gu->openFiles.find(path);
    return it == gu->openFiles.end() ? nullptr : &it->second;
}


// O_RDONLY is 0, so the access mode has to be taken out with O_ACCMODE before it is compared.
bool mode_is_write(int open_mode) {
    return (open_mode & O_ACCMODE) != O_RDONLY;
}


// A clock that never jumps, with fractions of a second, for T and Tc.
double now_in_seconds() {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return now.tv_sec + now.tv_nsec / 1e9;
}


// Keeps the first error, so that a later step that succeeds cannot hide it.
void keep_first_error(int &fxn_ret, int step_ret) {
    if (fxn_ret == 0 && step_ret < 0) {
        fxn_ret = step_ret;
    }
}


//---------------------------------------------------------------------------------A2 RPC calls

int watdfs_cli_lock(const char *path,rw_lock_mode_t mode ){
    DLOG("watdfs_cli_lock called for '%s'", path);

    // lock has 3 arguments.
    int ARG_COUNT = 3;

    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];

    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];

    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen;
    args[0] = (void *)path;


    arg_types[1] = (1u << ARG_INPUT) | (ARG_INT << 16u) ; // mode is input only and is integer
    args[1] = (void *)&mode;

    arg_types[2]= (1u << ARG_OUTPUT) | (ARG_INT << 16u); //retcode is output only and is integer
    int *retcode = new int(0);
    args[2] = (void*) retcode;

    arg_types[3] = 0;

    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"lock", arg_types, args);

    // HANDLE THE RETURN
    // The integer value watdfs_cli_lock will return.
    int fxn_ret = 0;
    if (rpc_ret < 0) {
        DLOG("lock rpc failed with error '%d'", rpc_ret);
        // Something went wrong with the rpcCall, return a sensible return
        // value. In this case lets return, -EINVAL
        fxn_ret = -EINVAL;
    } else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;

    // Finally return the value we got from the server.
    return fxn_ret;

}

int watdfs_cli_unlock(const char *path,rw_lock_mode_t mode ){
    DLOG("watdfs_cli_unlock called for '%s'", path);

    // unlock has 3 arguments.
    int ARG_COUNT = 3;

    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];

    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];

    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen;
    args[0] = (void *)path;


    arg_types[1] = (1u << ARG_INPUT) | (ARG_INT << 16u) ; // mode is input only and is integer
    args[1] = (void *)&mode;

    arg_types[2]= (1u << ARG_OUTPUT) | (ARG_INT << 16u); //retcode is output only and is integer
    int *retcode = new int(0);
    args[2] = (void*) retcode;

    arg_types[3] = 0;

    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"unlock", arg_types, args);

    // HANDLE THE RETURN
    // The integer value watdfs_cli_unlock will return.
    int fxn_ret = 0;
    if (rpc_ret < 0) {
        DLOG("unlock rpc failed with error '%d'", rpc_ret);
        // Something went wrong with the rpcCall, return a sensible return
        // value. In this case lets return, -EINVAL
        fxn_ret = -EINVAL;
    } else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;

    // Finally return the value we got from the server.
    return fxn_ret;

}


//////////////////////////////////////////////////////////////////////////////////////////////////////
int watdfs_rpc_getattr(void *userdata, const char *path, struct stat *statbuf) {
    // SET UP THE RPC CALL
    DLOG("watdfs_rpc_getattr called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;

    // Allocate space for the output arguments.
    void** args = new void* [ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1]; 

    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;

    // Fill in the arguments
    // The first argument is the path, it is an input only argument, and a char
    // array. The length of the array is the length of the path.
    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen;
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;

    // The second argument is the stat structure. This argument is an output
    // only argument, and we treat it as a char array. The length of the array
    // is the size of the stat structure, which we can determine with sizeof.
    arg_types[1] = (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) |
                   (uint) sizeof(struct stat); // statbuf
    args[1] = (void *)statbuf;

    // The third argument is the return code, an output only argument, which is
    // an integer.
    arg_types[2]= (1u << ARG_OUTPUT) | (ARG_INT << 16u); //retcode


    // The return code is not an array, so we need to hand args[2] an int*.
    // The int* could be the address of an integer located on the stack, or use
    // a heap allocated integer, in which case it should be freed.
    int retcode = 0;
    args[2] = (void*) &retcode;  //it should be address of the returned code that is 0 or -errno.
    // Finally, the last position of the arg types is 0. There is no
    // corresponding arg.
    arg_types[3] = 0;
    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"getattr", arg_types, args);

    // HANDLE THE RETURN
    // The integer value watdfs_cli_getattr will return.
    int fxn_ret = 0;
    if (rpc_ret < 0) {
        DLOG("getattr rpc failed with error '%d'", rpc_ret);
        // Something went wrong with the rpcCall, return a sensible return
        // value. In this case lets return, -EINVAL
        fxn_ret = -EINVAL;
    } else {
        // Our RPC call succeeded. However, it's possible that the return code
        // from the server is not 0, that is it may be -errno. Therefore, we
        // should set our function return value to the retcode from the server.

        fxn_ret = retcode;
    }


    if (fxn_ret < 0) {
        // If the return code of watdfs_cli_getattr is negative (an error), then
        // we need to make sure that the stat structure is filled with 0s. Otherwise,
        // FUSE will be confused by the contradicting return values.
        memset(statbuf, 0, sizeof(struct stat));
    }

    // Clean up the memory we have allocated.
    delete []args;

    // Finally return the value we got from the server.
    return fxn_ret;

}


// CREATE, OPEN AND CLOSE
int watdfs_rpc_mknod(void *userdata, const char *path, mode_t mode, dev_t dev) {
    // Called to create a file.
//##################ADDED
    DLOG("watdfs_rpc_mknod called for '%s'", path);

    // getattr has 4 arguments.
    int ARG_COUNT = 4;

    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];

    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];

    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen;
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;  //path was a pointer itself


    arg_types[1] =
            (1u << ARG_INPUT)  | (ARG_INT << 16u) ;
    args[1] = (void *) &mode; //mode was not a pointer, so I should pass its address


    arg_types[2] =
            (1u << ARG_INPUT) | (ARG_LONG << 16u) ;
    args[2] = (void *) &dev; //dev was not a pointer, so I should pass its address


    arg_types[3] =
            (1u << ARG_OUTPUT) | (ARG_INT << 16u) ;
    int *retcode = new int(0);
    args[3] = (void*) retcode; //retcode was a pointer itself

    // Finally, the last position of the arg types is 0. There is no
    // corresponding arg.
    arg_types[4] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"mknod", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) {
        DLOG("mknod rpc failed with error '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;

    // Finally return the value we got from the server.
    return fxn_ret;
}


int watdfs_rpc_open(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Called during open.
    // You should fill in fi->fh.
    DLOG("watdfs_rpc_open called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint)pathlen;
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;  //path was a pointer itself


    arg_types[1] = //fi is INPUT, OUTPUT, and CHAR_ARRAY
            (1u << ARG_INPUT) | (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u)
            | (uint) sizeof(struct fuse_file_info); // fi  ;
    args[1] = (void *) fi; //mode was not a pointer, so I should pass its address


    arg_types[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ;
    int *retcode = new int(0);
    args[2] = (void*) retcode; //retcode was a pointer itself
    // Finally, the last position of the arg types is 0. There is no
    // corresponding arg.
    arg_types[3] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"open", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) {
        DLOG("open rpc failed with error: '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;
    // Finally return the value we got from the server.
    return fxn_ret;
}


int watdfs_rpc_release(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Called during close, but possibly asynchronously.
    DLOG("watdfs_rpc_release called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;  //path was a pointer itself


    arg_types[1] = //fi is INPUT, OUTPUT, and CHAR_ARRAY
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR<< 16u) | (uint) sizeof(struct fuse_file_info); // fi  ;
    args[1] = (void *) fi; //mode was not a pointer, so I should pass its address


    arg_types[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ;//retcode
    int *retcode = new int(0);
    args[2] = (void*) retcode; //retcode was a pointer itself
    // Finally, the last position of the arg types is 0. There is no
    // corresponding arg.
    arg_types[3] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"release", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) { //rpc call didn't occured
        DLOG("release rpc failed with error '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else { // rpc call occured, and its value is in *retcode
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;
    // Finally return the value we got from the server.
    return fxn_ret;
}


// READ AND WRITE DATA
int watdfs_rpc_read(void *userdata, const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    // Read size amount of data at offset of file into buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("watdfs_rpc_read called for '%s'", path);


    int ARG_COUNT = 6;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;

    int fxn_ret = 0;
    size_t totalRead = 0;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path

    arg_types[2] = (1u << ARG_INPUT) | (ARG_LONG << 16u) ; //size

    arg_types[3]= (1u << ARG_INPUT) | (ARG_LONG << 16u) ; //offset

    arg_types[4] = (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR<< 16u) | (uint) sizeof(struct fuse_file_info); //fi

    arg_types[5] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ; //retcode
    int retcode = 0;

    arg_types[6] = 0;

    args[0] = (void *)path;
    args[4] = (void*) fi;
    args[5] = (void*) &retcode;

    while (totalRead < size) {
        size_t chunkSize = min(size - totalRead, (size_t) MAX_ARRAY_LEN);
        off_t newOffset = offset + totalRead;
        arg_types[1] =
                (1u << ARG_OUTPUT) | (1u << ARG_ARRAY) | (ARG_CHAR<< 16u) | (uint) chunkSize; // buf
        args[1] = (void *) (buf + totalRead);
        args[2] = (void*) &chunkSize;
        args[3] = (void *) &newOffset;

        // MAKE THE RPC CALL
        int rpc_ret = rpcCall((char *)"read", arg_types, args);

        //handling rpcCall error
        if (rpc_ret < 0) {
            DLOG("read rpc failed with error '%d'", rpc_ret);
            fxn_ret = -EINVAL;
            break;
        }
        if (retcode < 0) {
            fxn_ret = retcode;
            break;
        }
        totalRead += retcode;
        if ((size_t) retcode < chunkSize) { //end of the file
            break;
        }
    }

    // Clean up the memory we have allocated.
    delete []args;
    // Finally return the value we got from the server.
    return fxn_ret < 0 ? fxn_ret : (int) totalRead;
}


int watdfs_rpc_write(void *userdata, const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    // Write size amount of data at offset of file from buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("watdfs_rpc_write called for '%s'", path);
    // getattr has 3 arguments.
    int ARG_COUNT = 6;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    int fxn_ret = 0;
    size_t totalWrite = 0;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path


    arg_types[2] = (1u << ARG_INPUT) | (ARG_LONG << 16u) ; //size


    arg_types[3]= (1u << ARG_INPUT) | (ARG_LONG << 16u) ; //offset


    arg_types[4] = (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR<< 16u) | (uint) sizeof(struct fuse_file_info); //fi


    arg_types[5] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ; //retcode
    int retcode = 0;

    arg_types[6] = 0;

    args[0] = (void *)path;
    args[4] = (void*) fi;
    args[5] = (void*) &retcode;


    while (totalWrite < size) {
        size_t chunkSize = min(size - totalWrite, (size_t) MAX_ARRAY_LEN);
        off_t newOffset = offset + totalWrite;
        arg_types[1] =
                (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR<< 16u) | (uint) chunkSize; // buf
        args[1] = (void *) (buf + totalWrite);
        args[2] = (void*) &chunkSize;
        args[3] = (void *) &newOffset;

        // MAKE THE RPC CALL
        int rpc_ret = rpcCall((char *)"write", arg_types, args);

        //handling rpcCall error
        if (rpc_ret < 0) {
            DLOG("write rpc failed with error '%d'", rpc_ret);
            fxn_ret = -EINVAL;
            break;
        }
        if (retcode < 0) {
            fxn_ret = retcode;
            break;
        }
        totalWrite += retcode;
        if ((size_t) retcode < chunkSize) { //the server could not write everything
            break;
        }
    }

    // Clean up the memory we have allocated.
    delete []args;
    // Finally return the value we got from the server.
    return fxn_ret < 0 ? fxn_ret : (int) totalWrite;
}


int watdfs_rpc_truncate(void *userdata, const char *path, off_t newsize) {
    // Change the file size to newsize.
    DLOG("watdfs_rpc_truncate called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;


    arg_types[1] = //fi is INPUT, OUTPUT, and CHAR_ARRAY
            (1u << ARG_INPUT) | (ARG_LONG<< 16u) ; // newsize
    args[1] = (void *) &newsize;


    arg_types[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ; //retcode
    int *retcode = new int(0);
    args[2] = (void*) retcode;


    arg_types[3] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"truncate", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) {
        DLOG("truncate rpc failed with error '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;
    // Finally return the value we got from the server.
    return fxn_ret;
}


int watdfs_rpc_fsync(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Force a flush of file data.
    DLOG("watdfs_rpc_fsync called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;


    arg_types[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) sizeof(struct fuse_file_info); // fi
    args[1] = (void *) fi;


    arg_types[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ; //retcode
    int *retcode = new int(0);
    args[2] = (void*) retcode;


    arg_types[3] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"fsync", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) {
        DLOG("fsync rpc failed with error '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;
    // Finally return the value we got from the server.
    return fxn_ret;
}


// CHANGE METADATA
int watdfs_rpc_utimensat(void *userdata, const char *path, const struct timespec ts[2]) {
    // Change file access and modification times.
    DLOG("watdfs_rpc_utimensat called for '%s'", path);

    // getattr has 3 arguments.
    int ARG_COUNT = 3;
    // Allocate space for the output arguments.
    void **args = new void*[ARG_COUNT];
    // Allocate the space for arg types, and one extra space for the null
    // array element.
    int arg_types[ARG_COUNT + 1];
    // The path has string length (strlen) + 1 (for the null character).
    int pathlen = strlen(path) + 1;


    arg_types[0] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) pathlen; //path
    // For arrays the argument is the array pointer, not a pointer to a pointer.
    args[0] = (void *)path;


    arg_types[1] =
            (1u << ARG_INPUT) | (1u << ARG_ARRAY) | (ARG_CHAR << 16u) | (uint) (2* sizeof(struct timespec)); // ts
    args[1] = (void *) ts; //ts is an array so it doesn't need *


    arg_types[2] = (1u << ARG_OUTPUT) | (ARG_INT << 16u) ; //retcode
    int *retcode = new int(0);
    args[2] = (void*) retcode;


    arg_types[3] = 0;


    // MAKE THE RPC CALL
    int rpc_ret = rpcCall((char *)"utimensat", arg_types, args);

    // HANDLE THE RETURN
    int fxn_ret = 0;

    //handling rpcCall error
    if (rpc_ret < 0) {
        DLOG("utimensat rpc failed with error '%d'", rpc_ret);
        fxn_ret = -EINVAL; // Handle the rpcCall error appropriately.
    }
    else {
        fxn_ret = *retcode;
    }

    // Clean up the memory we have allocated.
    delete []args;
    delete retcode;
    // Finally return the value we got from the server.
    return fxn_ret;
}


//---------------------------------------------------------------------------------
// SETUP AND TEARDOWN
void *watdfs_cli_init(struct fuse_conn_info *conn, const char *path_to_cache,
                      time_t cache_interval, int *ret_code) {
    // `rpcClientInit` may fail, for example, if an incorrect port was exported.
    *ret_code = rpcClientInit();
    if (*ret_code < 0) {
        DLOG("--- rpcClientInit failed with %d ---", *ret_code);
    }

    // The value that is returned here is passed as userdata to the other functions.
    struct globalUserdata *userdata = new struct globalUserdata;
    userdata->path_to_cache = path_to_cache;
    userdata->cache_interval = cache_interval;
    return (void*) userdata;
}

void watdfs_cli_destroy(void *userdata) {
    delete (struct globalUserdata *) userdata;
    rpcClientDestroy();
}

//---------------------------------------------------------------------------------------A3 transfers
// Creates the directories of the cached copy, for a file in a subdirectory of the server.
int make_cache_dirs(const string &cli_file_path, size_t cache_dir_len) {
    for (size_t pos = cli_file_path.find('/', cache_dir_len + 1); pos != string::npos; pos = cli_file_path.find('/', pos + 1)) {
        if (mkdir(cli_file_path.substr(0, pos).c_str(), 0775) < 0 && errno != EEXIST) {
            return -errno;
        }
    }
    return 0;
}


// Opens the cached copy for a download: created if it is missing, emptied if it is there.
int open_cached_copy(void *userdata, const char *path) {
    struct globalUserdata *gu = (struct globalUserdata*) userdata;
    string cli_file_path = get_cli_full_path(userdata, path);

    int ret = make_cache_dirs(cli_file_path, gu->path_to_cache.size());
    if (ret < 0) {
        return ret;
    }
    chmod(cli_file_path.c_str(), 0600); //a copy of a read-only file must stay replaceable; no copy yet is fine
    int fd = open(cli_file_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    return fd < 0 ? -errno : fd;
}


// Copies the whole file from the server to the cache, under the read lock of the server.
int download_from_server(void *userdata, const char *path) {
//---------------------------------------------------------------- apply READ lock on the server
    int fxn_ret = watdfs_cli_lock(path, RW_READ_LOCK);
    if (fxn_ret < 0) {
        DLOG("---Failed to READ lock the file on the server in the download_from_server function---");
        return fxn_ret; //no transfer without the lock
    }

//1: get the attributes and open the file on the server, before the old copy is touched
    struct stat statbuf;
    struct fuse_file_info fi = {};
    fi.flags = O_RDONLY; //because we just want to read from the file
    fxn_ret = watdfs_rpc_getattr(userdata, path, &statbuf);
    if (fxn_ret == 0) {
        fxn_ret = watdfs_rpc_open(userdata, path, &fi);
    }

    if (fxn_ret == 0) {
//2: truncate the cached copy to 0
        int fd = open_cached_copy(userdata, path);
        fxn_ret = min(fd, 0);

//3: read the file from the server and write it to the cached copy, piece by piece
        vector<char> buf(MAX_ARRAY_LEN);
        for (off_t done = 0; fxn_ret == 0 && done < statbuf.st_size; ) {
            size_t piece = min((off_t) buf.size(), statbuf.st_size - done);
            int read_rpc = watdfs_rpc_read(userdata, path, buf.data(), piece, done, &fi);
            if (read_rpc != (int) piece) {
                fxn_ret = read_rpc < 0 ? read_rpc : -EIO;
                break;
            }
            ssize_t written = pwrite(fd, buf.data(), piece, done);
            if (written != (ssize_t) piece) {
                fxn_ret = written < 0 ? -errno : -EIO;
            }
            done += piece;
        }

//4: the copy gets the times and permissions of the server file, so that T_client == T_server
        struct timespec ts[2] = {statbuf.st_atim, statbuf.st_mtim};
        if (fxn_ret == 0 && (futimens(fd, ts) < 0 || fchmod(fd, statbuf.st_mode & 07777) < 0)) {
            fxn_ret = -errno;
        }

//5: close the file on both sides
        if (fd >= 0 && close(fd) < 0) {
            keep_first_error(fxn_ret, -errno);
        }
        keep_first_error(fxn_ret, watdfs_rpc_release(userdata, path, &fi));
    }

//---------------------------------------------------------------------------- release READ lock on the server
    keep_first_error(fxn_ret, watdfs_cli_unlock(path, RW_READ_LOCK));

    DLOG("---download_from_server returns %d---", fxn_ret);
    return fxn_ret;
}


// Copies the whole cached copy to the server, under the write lock of the server. server_fi is the
// descriptor that the writer keeps open there.
int upload_to_server(void *userdata, const char *path, struct fuse_file_info *server_fi) {
//---------------------------------------------------------------- apply write lock on the server
    int fxn_ret = watdfs_cli_lock(path, RW_WRITE_LOCK);
    if (fxn_ret < 0) {
        DLOG("---Failed to WRITE lock the file on the server in the upload_to_server function---");
        return fxn_ret; //no transfer without the lock
    }

//1: open the cached copy and get its attributes, before the file on the server is touched
    struct stat statbuf;
    int fd = open(get_cli_full_path(userdata, path).c_str(), O_RDONLY);
    if (fd < 0 || fstat(fd, &statbuf) < 0) {
        fxn_ret = -errno;
    }

//2: truncate the file on the server to 0
    if (fxn_ret == 0) {
        fxn_ret = watdfs_rpc_truncate(userdata, path, 0);
    }

//3: read the cached copy and write it to the server, piece by piece
    vector<char> buf(MAX_ARRAY_LEN);
    for (off_t done = 0; fxn_ret == 0 && done < statbuf.st_size; ) {
        size_t piece = min((off_t) buf.size(), statbuf.st_size - done);
        ssize_t read_ret = pread(fd, buf.data(), piece, done);
        if (read_ret != (ssize_t) piece) {
            fxn_ret = read_ret < 0 ? -errno : -EIO;
            break;
        }
        int write_rpc = watdfs_rpc_write(userdata, path, buf.data(), piece, done, server_fi);
        if (write_rpc != (int) piece) {
            fxn_ret = write_rpc < 0 ? write_rpc : -EIO;
        }
        done += piece;
    }

//4: the server gets the times of the cached copy, so that T_server == T_client; not after an error, it would look fresh
    if (fxn_ret == 0) {
        struct timespec ts[2] = {statbuf.st_atim, statbuf.st_mtim};
        fxn_ret = watdfs_rpc_utimensat(userdata, path, ts);
    }

//5: close the cached copy
    if (fd >= 0) {
        close(fd);
    }

//------------------------------------------------------------------ release write lock on the server
    keep_first_error(fxn_ret, watdfs_cli_unlock(path, RW_WRITE_LOCK));

    DLOG("---upload_to_server returns %d---", fxn_ret);
    return fxn_ret;
}


//---------------------------------------------------------------------------------------A3 freshness
bool freshness_check(void *userdata, const char *path, struct fileInfo *info) {
    struct globalUserdata *gu = (struct globalUserdata*) userdata;
    double T = now_in_seconds();

//checking the first condition, without the server
    if (T - info->Tc < gu->cache_interval) {
        return true;
    }

//checking the second condition; if an attribute call fails, the transfer that follows reports the error
    struct stat statbuf_client;
    struct stat statbuf_server;
    if (stat(get_cli_full_path(userdata, path).c_str(), &statbuf_client) < 0 || watdfs_rpc_getattr(userdata, path, &statbuf_server) < 0) {
        return false;
    }
    if (statbuf_client.st_mtim.tv_sec == statbuf_server.st_mtim.tv_sec && statbuf_client.st_mtim.tv_nsec == statbuf_server.st_mtim.tv_nsec) {
        info->Tc = T;
        return true;
    }
    return false;
}


// The check before a read: downloads the file again if the cached copy is not fresh.
int refresh_before_read(void *userdata, const char *path, struct fileInfo *info) {
    if (freshness_check(userdata, path, info)) {
        return 0;
    }
    double T = now_in_seconds();
    int ret = download_from_server(userdata, path);
    if (ret == 0) {
        info->Tc = T;
    }
    return ret;
}


// Uploads the file of a writer and renews Tc, because both copies are the same after it.
int flush_to_server(void *userdata, const char *path, struct fileInfo *info) {
    int ret = upload_to_server(userdata, path, &info->server_info);
    if (ret == 0) {
        info->Tc = now_in_seconds();
    }
    return ret;
}


// The check at the end of a write call: uploads the file if the interval is over and the copies differ.
int flush_after_write(void *userdata, const char *path, struct fileInfo *info) {
    return freshness_check(userdata, path, info) ? 0 : flush_to_server(userdata, path, info);
}


//---------------------------------------------------------------------------------------------------------local functions
int watdfs_cli_open(void *userdata, const char *path, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_open called for local operations----");
    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    bool flag_is_write = mode_is_write(fi->flags);

// 1: check if the file is already open on the client, before the server can answer with -EACCES
    if (get_open_file(userdata, path) != nullptr) {
        DLOG("---file is already open in client side---");
        return -EMFILE;
    }

//2: check if file exist on the server, and create it there if O_CREAT asks for it
    struct stat statbuf;
    int fxn_ret = watdfs_rpc_getattr(userdata, path, &statbuf);
    if (fxn_ret == -ENOENT && (fi->flags & O_CREAT)) {
        fxn_ret = watdfs_rpc_mknod(userdata, path, S_IFREG | 0664, 0);
    }
    else if (fxn_ret == 0 && !S_ISREG(statbuf.st_mode)) { //a directory, such as the mount point, is never cached
        fxn_ret = -EISDIR;
    }
    if (fxn_ret < 0) {
        return fxn_ret;
    }

//3: a writer opens the file on the server before the download, so that no other writer can change it in between
    struct fileInfo info = {};
    info.open_mode = fi->flags;
    info.server_info.flags = fi->flags & O_ACCMODE; //an upload writes at given offsets, so O_APPEND stays local
    if (flag_is_write) {
        fxn_ret = watdfs_rpc_open(userdata, path, &info.server_info);
        if (fxn_ret < 0) { //-EACCES if another client has the file open for writing
            DLOG("---failed to open file on the server in watdfs_cli_open function %d---", fxn_ret);
            return fxn_ret;
        }
    }

//4: download the file, then open the cached copy with the flags of the application
    info.Tc = now_in_seconds();
    fxn_ret = download_from_server(userdata, path);
    if (fxn_ret == 0) {
        info.fh = open(get_cli_full_path(userdata, path).c_str(), fi->flags & ~(O_CREAT | O_EXCL)); //the copy exists now
        fxn_ret = info.fh < 0 ? -errno : 0;
    }
    if (fxn_ret < 0) {
        DLOG("---failed to download or open the cached copy in watdfs_cli_open function %d---", fxn_ret);
        if (flag_is_write) {
            watdfs_rpc_release(userdata, path, &info.server_info); //otherwise nobody could write the file any more
        }
        return fxn_ret;
    }

//5: register the open file
    gd->openFiles[path] = info;
    fi->fh = info.fh;
    return 0;
}


int watdfs_cli_release(void *userdata, const char *path, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_release called for local operations----");
    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    struct fileInfo *info = get_open_file(userdata, path);
    if (info == nullptr) {
        DLOG("---file is not open in client side to be closed---");
        return -EBADF;
    }

    int fxn_ret = 0;
    bool flag_is_write = mode_is_write(info->open_mode);

//1: a writer always writes the file back
    if (flag_is_write) {
        fxn_ret = flush_to_server(userdata, path, info);
    }

//2: close the cached copy, which stays in the cache directory
    if (close(info->fh) < 0) {
        keep_first_error(fxn_ret, -errno);
    }

//3: close the file on the server, also after a failed upload, so that the next writer can open it
    if (flag_is_write) {
        keep_first_error(fxn_ret, watdfs_rpc_release(userdata, path, &info->server_info));
    }

//4: free the file metadata
    gd->openFiles.erase(path);
    return fxn_ret;
}


int watdfs_cli_getattr(void *userdata, const char *path, struct stat *statbuf) {
    DLOG("---watdfs_cli_getattr called for local operations----%s", path);
    int fxn_ret = 0;
    struct fuse_file_info fi = {};
    fi.flags = O_RDONLY;
    struct fileInfo *info = get_open_file(userdata, path);
    bool was_open = info != nullptr;

// 1: get a fresh copy; a writer has the newest one already
    if (!was_open) {
        fxn_ret = watdfs_cli_open(userdata, path, &fi);
        if (fxn_ret == -EISDIR || fxn_ret == -EACCES) { //a directory or a file without read permission still has attributes
            return watdfs_rpc_getattr(userdata, path, statbuf);
        }
    }
    else if (!mode_is_write(info->open_mode)) {
        fxn_ret = refresh_before_read(userdata, path, info);
    }

// 2: get file attributes locally
    if (fxn_ret == 0) {
        if (stat(get_cli_full_path(userdata, path).c_str(), statbuf) < 0) {
            fxn_ret = -errno;
        }
        if (!was_open) {
            keep_first_error(fxn_ret, watdfs_cli_release(userdata, path, &fi));
        }
    }

    if (fxn_ret < 0) { //FUSE takes a filled structure for an existing file
        memset(statbuf, 0, sizeof(struct stat));
    }
    return fxn_ret;
}


int watdfs_cli_mknod(void *userdata, const char *path, mode_t mode, dev_t dev) {
    DLOG("---watdfs_cli_mknod called for local operations----");
    struct fileInfo *info = get_open_file(userdata, path);
    if (info != nullptr && !mode_is_write(info->open_mode)) {
        return -EMFILE;
    }

// 1: create the file on the server, which returns -EEXIST if it is there already
    int fxn_ret = watdfs_rpc_mknod(userdata, path, mode, dev);
    if (fxn_ret < 0) {
        DLOG("---failed to create file on the server in watdfs_cli_mknod function--- %s", path);
        return fxn_ret;
    }

// 2: create the cached copy; a copy left by a file that was deleted on the server is emptied
    int fd = open_cached_copy(userdata, path);
    if (fd < 0) {
        return fd;
    }
    close(fd);
    return 0;
}


int watdfs_cli_read(void *userdata, const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_read called for local operations----");
    struct fileInfo *info = get_open_file(userdata, path);
    if (info == nullptr || (info->open_mode & O_ACCMODE) == O_WRONLY) {
        DLOG("---file is not open for reading in client side, in watdfs_cli_read function---");
        return -EBADF;
    }

// a writer reads its own changes, only a reader checks for a newer file
    if (!mode_is_write(info->open_mode)) {
        int refresh_ret = refresh_before_read(userdata, path, info);
        if (refresh_ret < 0) {
            DLOG("---failed to download file from the server in watdfs_cli_read function %d", refresh_ret);
            return refresh_ret;
        }
    }

    int ret = pread(info->fh, buf, size, offset);
    return ret < 0 ? -errno : ret;
}


int watdfs_cli_write(void *userdata, const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_write called for local operations----");
    struct fileInfo *info = get_open_file(userdata, path);
    if (info == nullptr) {
        return -EBADF;
    }
    if (!mode_is_write(info->open_mode)) {
        DLOG("---file is open in O_RDONLY mode in watdfs_cli_write function, you have no permission for write on it---");
        return -EMFILE;
    }

    int ret = pwrite(info->fh, buf, size, offset);
    if (ret < 0) {
        ret = -errno;
        DLOG("---failed to write file locally in watdfs_cli_write function %d", ret);
        return ret;
    }

    int flush_ret = flush_after_write(userdata, path, info);
    return flush_ret < 0 ? flush_ret : ret;
}


// Finds the entry for a truncate or utimensat; a file that is not open is opened with fi for this one call.
int open_for_change(void *userdata, const char *path, struct fuse_file_info *fi, struct fileInfo **info) {
    *info = get_open_file(userdata, path);
    if (*info != nullptr) {
        return mode_is_write((*info)->open_mode) ? 0 : -EMFILE;
    }
    fi->flags = O_WRONLY;
    return watdfs_cli_open(userdata, path, fi);
}


int watdfs_cli_truncate(void *userdata, const char *path, off_t newsize) {
    DLOG("---watdfs_cli_truncate called for local operations----");
    struct fuse_file_info fi = {};
    struct fileInfo *info;
    int fxn_ret = open_for_change(userdata, path, &fi, &info);
    if (fxn_ret < 0) {
        DLOG("---failed to open file in watdfs_cli_truncate function %d", fxn_ret);
        return fxn_ret;
    }

    if (truncate(get_cli_full_path(userdata, path).c_str(), newsize) < 0) {
        fxn_ret = -errno;
    }

    if (info == nullptr) { //opened here: release uploads the file
        keep_first_error(fxn_ret, watdfs_cli_release(userdata, path, &fi));
    }
    else if (fxn_ret == 0) {
        fxn_ret = flush_after_write(userdata, path, info);
    }
    return fxn_ret;
}


int watdfs_cli_fsync(void *userdata, const char *path, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_fsync called for local operations----");
    struct fileInfo *info = get_open_file(userdata, path);
    if (info == nullptr) {
        return -EBADF;
    }
    if (!mode_is_write(info->open_mode)) {
        DLOG("---file is open in O_RDONLY mode in watdfs_cli_fsync, so there is nothing to flush---");
        return -EMFILE;
    }

    if (fsync(info->fh) < 0) {
        return -errno;
    }
    int fxn_ret = flush_to_server(userdata, path, info);
    if (fxn_ret == 0) { //the server puts the file on its disk too
        fxn_ret = watdfs_rpc_fsync(userdata, path, &info->server_info);
    }
    return fxn_ret;
}


// CHANGE METADATA
int watdfs_cli_utimensat(void *userdata, const char *path, const struct timespec ts[2]) {
    DLOG("---watdfs_cli_utimensat called for local operations----");
    struct fuse_file_info fi = {};
    struct fileInfo *info;
    int fxn_ret = open_for_change(userdata, path, &fi, &info);
    if (fxn_ret < 0) {
        DLOG("---failed to open file in watdfs_cli_utimensat function %d", fxn_ret);
        return fxn_ret;
    }

    if (utimensat(AT_FDCWD, get_cli_full_path(userdata, path).c_str(), ts, 0) < 0) {
        fxn_ret = -errno;
    }

    if (info == nullptr) { //opened here: release uploads the file with its new times
        keep_first_error(fxn_ret, watdfs_cli_release(userdata, path, &fi));
    }
    else if (fxn_ret == 0) {
        fxn_ret = flush_after_write(userdata, path, info);
    }
    return fxn_ret;
}
