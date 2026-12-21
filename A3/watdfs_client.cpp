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
    int fxn_ret = 0;
    int ret = 0;
    int rpc_open;
    int open_ret;
    int file_flags = fi->flags;
    DLOG("printing userdata path\n%s\n", userdata);
    DLOG("printing relative path\n%s\n", path);

    char *cli_file_path = get_cli_full_path(userdata, path);

    string str_path (cli_file_path);
    string rel_path(path);
    struct fuse_file_info* server_fi = new struct fuse_file_info[1];
    struct fuse_file_info* client_fi = new struct fuse_file_info[1];
    server_fi->flags = file_flags;
    client_fi->flags = file_flags;


    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    bool flag_is_write = ((file_flags & O_WRONLY) == O_WRONLY) || ((file_flags & O_RDWR) == O_RDWR);


// 1: check if the file is already open on the client
    if (check_file_is_open((void *)userdata, cli_file_path)){
        DLOG("---file is already open in client side---");
        fxn_ret = -EMFILE; //OS is denying your program to open more files
        delete cli_file_path;
        return fxn_ret;
    }


//2: check if file exist on the server
    struct stat *statbuf = new struct stat;
    DLOG("before get_attribute full path:\n%s\n", cli_file_path);
    DLOG("before get_attribute rel path:\n%s\n", path);


    DLOG("Path value before getat in download_from_server %s\n", path);
    int rpc_getattr;
    rpc_getattr = watdfs_rpc_getattr((void *)userdata, path, statbuf);
    //rpc_getattr = 0;
    //statbuf->st_atime = 0;
    //statbuf->st_mtime = 0;
    //statbuf->st_size = 0;
    //statbuf->st_mode = O_RDONLY;

    //||||||||||||||||||||||||||||||

	DLOG("rpc_getattr: %d statbuf: st_atime %d statbuf: st_mtime %d\n", rpc_getattr, statbuf->st_atime, statbuf->st_mtime);

    if(rpc_getattr < 0 && (file_flags & O_CREAT) == O_CREAT && rel_path != "/"){
        int rpc_mknod = watdfs_rpc_mknod((void *)userdata, path, 0755, 0);
        if(rpc_mknod < 0){
            fxn_ret = rpc_mknod;
        }
        ret = mknod(cli_file_path, 0755, 0);
        if(ret < 0){
            fxn_ret = -errno;
        }
        if(flag_is_write){
            rpc_open = watdfs_rpc_open((void *)userdata, path, server_fi);
            if(rpc_open < 0){
                if(rpc_open == -EACCES){
                    DLOG("---your requested flag to open is write, and there is writer on the file on server side---");
                }
                fxn_ret = rpc_open;

                delete cli_file_path;
                delete server_fi;
                delete statbuf;
                return fxn_ret;
            }
            else
            {
                server_fi->fh = rpc_open;
            }
            //if(rpc_open == 0){
            //    gd->openFiles[str_path].server_info = server_fi;
            //}
        }
        //open file in cliet side
        open_ret = open(cli_file_path,file_flags);
        if(open_ret < 0){
            fxn_ret = -errno;

            delete cli_file_path;
            delete statbuf;
            //return fxn_ret;
        }
        else
        {
            client_fi->fh = open_ret;
        }
        //if(open_ret == 0){
        //    gd->openFiles[str_path].fh = open_ret;
        //    gd->openFiles[str_path].is_open = true;
        //    gd->openFiles[str_path].open_mode = file_flags;

        //    //fill the fi.fh
        //    fi->fh = open_ret;

        //    delete cli_file_path;
        //    delete statbuf;
        //    return 0;
        //}
    
    }
    else if(rpc_getattr < 0 && (file_flags & O_CREAT) != O_CREAT)
    {
        return -ENOENT;
    }


	ret = stat(cli_file_path, statbuf);
    DLOG("statbuf->st_mode, statbuf->st_dev, full_path: %d    %d      %s\n", statbuf->st_mode, statbuf->st_dev, cli_file_path);
    if(rpc_getattr == 0){

        if (ret<0) {
            ret = mknod(cli_file_path, 0755, 0);
            DLOG("Return value of local mknod is: %d for watdfs_cli_open\n", ret);
            DLOG("---failed to create file on the client in watdfs_cli_open function---");
            delete cli_file_path;
            delete statbuf;
            fxn_ret = -errno;
            return fxn_ret;
        }
        
        int download_ret;
        if (rel_path != "/") {
            download_ret = download_from_server((void*)userdata, path);
        }
            if(download_ret < 0){
                fxn_ret = download_ret;
                DLOG("---failed to download file from the server in watdfs_cli_open function---");
                delete cli_file_path;
                delete statbuf;
                return fxn_ret;
        }

        if(flag_is_write){
            int rpc_open = 0;
            if (rel_path != "/") {
                rpc_open = watdfs_rpc_open((void*)userdata, path, server_fi);
            }
            if(rpc_open < 0){
                if(rpc_open == -EACCES){
                    DLOG("---your requested flag to open is write, and there is writer on the file on server side---");
                }
                fxn_ret = rpc_open;

                delete cli_file_path;
                delete server_fi;
                delete statbuf;
                return fxn_ret;
            }
            else
            {
                server_fi->fh = rpc_open;
            }
        }
        //open file in cliet side
        open_ret = open(cli_file_path, file_flags);
        if (open_ret < 0) {
            fxn_ret = -errno;

            delete cli_file_path;
            delete statbuf;
            //return fxn_ret;
        }
        else
        {
            client_fi->fh = open_ret;
        }
    }
    if(rpc_open >= 0){
        gd->openFiles[str_path].server_info = server_fi;
        gd->openFiles[str_path].open_mode = file_flags;
        gd->openFiles[str_path].is_open = true;
        delete cli_file_path;
        delete statbuf;
    }
    if(open_ret >= 0){
        gd->openFiles[str_path].client_info = client_fi;
        fi->fh = open_ret;
    }
    //fill the fi.fh
    return open_ret;
}


int watdfs_cli_getattr(void *userdata, const char *path, struct stat *statbuf) {
    DLOG("---watdfs_cli_getattr called for local operations----%s",path);
    statbuf = new struct stat;
    //int fxn_ret = 0;
    //int ret = 0;

    //struct globalUserdata *gd = (struct globalUserdata*) userdata;
    //char *cli_file_path = get_cli_full_path(userdata, path);
    //string str_path (cli_file_path);
    
// 1: check if the file is not open on the client
    //if (!check_file_is_open((void *)userdata, cli_file_path)){
    //    DLOG("---file is not open in client side---");
    //    //open file calling watdfs_cli_open
    //    struct fuse_file_info *fi = new struct fuse_file_info;
    //    fi->flags = O_RDONLY;
    //    int open_ret = watdfs_cli_open((void *)userdata, path, fi);
    //    if (open_ret < 0){
    //        DLOG("---failed to open the file in watdfs_cli_getattr function %d---", open_ret);
    //        fxn_ret = open_ret;
    //    }
    //    //get file attributes locally
    //    ret = stat(cli_file_path, statbuf);
    //    if(ret < 0){
    //        DLOG("---failed to get file attributes locally in watdfs_cli_getattr function %d---", ret);
    //        fxn_ret = -errno;
    //        memset(statbuf, 0, sizeof(struct stat));
    //        delete cli_file_path;
    //        return fxn_ret;
    //        }
    //    //close the file
    //    //int close_ret = watdfs_cli_release((void *)userdata, path, &fi);
    //    //if (close_ret < 0){
    //    //    DLOG("---failed to close the file in watdfs_cli_getattr function %d---", close_ret);
    //    //    fxn_ret = close_ret;
    //    //}
    //}
// 2: if file is already open on the client
    //else{
    //    DLOG("---file is already open in client side---");
    //    //check opend file mode
    //    int file_mode = (gd->openFiles)[str_path].open_mode & O_RDONLY;
    //    if(file_mode == O_RDONLY){
    //        DLOG("---file is already open in O_RDONLY mode in watdfs_cli_getattr function---");
    //        //check file freshness
    //        int freshness_ret = freshness_check((void *)userdata, path);
    //        if(freshness_ret == 0){
    //            //file is not fresh
    //            DLOG("---file is not fresh in watdfs_cli_getattr function---");
    //            //download the file from the server
    //            int download_ret = download_from_server((void *)userdata, path);
    //            if (download_ret < 0){
    //                DLOG("---failed to download file from the server in watdfs_cli_getattr function %d---", download_ret);
    //                fxn_ret = download_ret;
    //            }
    //        }
    //        //get file attributes locally
    //        ret = stat(cli_file_path, statbuf);
    //        if(ret < 0){
    //            DLOG("---failed to get file attributes locally in watdfs_cli_getattr function %d---", ret);
    //            fxn_ret = -errno;
    //            memset(statbuf, 0, sizeof(struct stat));
    //            delete cli_file_path;
    //            return fxn_ret;
    //        }
    //    }

    //    else{ //file is not open in O_RDONLY mode so get attributes locally
    //        ret = stat(cli_file_path, statbuf);
    //        if(ret < 0){
    //            DLOG("---failed to get file attributes locally in watdfs_cli_getattr function for file with write mode %d", ret);
    //            fxn_ret = ret;
    //            memset(statbuf, 0, sizeof(struct stat));
    //            delete cli_file_path;
    //            return fxn_ret;
    //        }
    //    }
    //}
    int attrib_ret = watdfs_rpc_getattr(userdata, path, statbuf);
    if (attrib_ret == 0)
        DLOG("Atrribute was fetched successfully in watdfs_cli_getattr");
    else
        DLOG("Failed to fetch atrribute in watdfs_cli_getattr");

    //delete cli_file_path;
    return attrib_ret;
}


int watdfs_cli_mknod(void *userdata, const char *path, mode_t mode, dev_t dev) {
    DLOG("---watdfs_cli_mknod called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_cli_file_path (cli_file_path);
    string str_path (path);

// 1: check if the file exist on the server
    struct stat *statbuf = new struct stat;
    DLOG("Path value before getat in download_from_server %s\n", path);
    int rpc_getattr = watdfs_rpc_getattr((void *)userdata, path, statbuf);

    if(rpc_getattr< 0){ //maybe file does not exist on the server
        int rpc_mknod = watdfs_rpc_mknod((void *)userdata, path, mode, dev);

        if(rpc_mknod < 0){
            DLOG("---failed to create file on the server in watdfs_cli_mknod function--- %s",path);
            fxn_ret = rpc_mknod;
        }

        ret = mknod(cli_file_path, mode, dev);
        if(ret < 0){
            DLOG("---failed to create file on the client in watdfs_cli_mknod function when rpc_getattr< 0---");
            fxn_ret = -errno;
        }
    }
    else{ //file exist on the server
        if(true/*!check_file_is_open((void*)userdata, path)*/) {
            ret = mknod(cli_file_path, mode, dev);
            if(ret < 0){
                DLOG("---failed to create file on the client in watdfs_cli_mknod function when rpc_getattr >= 0---");
                fxn_ret = -errno;
            }   
        }
        else{
            DLOG("---file already exists on both client and server side---");
            return -EEXIST;
        }
        

    }
    
    
    delete cli_file_path;
    return fxn_ret;
}


int watdfs_cli_release(void *userdata, const char *path, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_release called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_cli_file_path (cli_file_path);
    string str_path (path);
    int file_flags = gd->openFiles[str_path].open_mode;
    bool flag_is_write = ((file_flags & O_WRONLY) == O_WRONLY) || ((file_flags & O_RDWR) == O_RDWR);

// 1: check if the file is not open on the client
    if (!check_file_is_open((void *)userdata, path)){
        DLOG("---file is not open in client side to be closed---");
        return -EBADF; //this file descriptor has been closed
    }
//2: fiel is already open on the client
    else{
        DLOG("---file is open on client side, close process begins---");
        //check opend file mode
        
        if(flag_is_write){
            DLOG("---the opened file flag is WRITE mode in watdfs_cli_release function---");
            //file is opened in write mode, so fluch the file to the server
            int rpc_upload = upload_to_server((void *)userdata, path);
            if(rpc_upload < 0){
                DLOG("---failed to upload file to the server in watdfs_cli_release function %d", rpc_upload);
                fxn_ret = rpc_upload;
            }
            //update Tc
            //gd->openFiles[str_path].Tc = time(0);    
        }
        
        //get file fh
        int fh = (gd->openFiles)[str_path].client_info->fh;
        ret = close(fh);
        if (ret < 0){
            DLOG("---failed to close file locally in watdfs_cli_release function %d", ret);
            fxn_ret = -errno;
            delete cli_file_path;
            return fxn_ret;
        }

        if(gd->openFiles[str_path].server_info->fh > 0){
            int rpc_release = watdfs_rpc_release((void *)userdata, path, gd->openFiles[str_path].server_info);
            if(rpc_release < 0){
                DLOG("---failed to release file on the server in watdfs_cli_release function %d", rpc_release);
                fxn_ret = rpc_release;
                delete cli_file_path;
                return fxn_ret;
            }
            //update server_fh
            gd->openFiles[str_path].server_info->fh = -100;
        }

        //FIXME: free the file metdata
        //gd->openFiles[str_path].client_info->fh = -100;
        //gd->openFiles[str_path].open_mode = -100;
        //gd->openFiles[str_path].is_open = false;
        gd->openFiles.erase(str_path); //remove

    }
    
    delete cli_file_path;
    return fxn_ret;

}


int watdfs_cli_read(void *userdata, const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_read called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_cli_file_path (cli_file_path);
    string str_path (path);

// 1: check if the file is not open on the client   
    if (!check_file_is_open((void *)userdata, path)){ //file is not open in client side
        DLOG("---file is not open in client side, in watdfs_cli_read function---");
        return -EBADF; //this file descriptor has been closed
    }

    else{ //file is already open on the client

        //get the file fh
        int fh = (gd->openFiles)[str_path].client_info->fh;

        //get the file open mode
        int mode = (gd->openFiles)[str_path].open_mode ;
        if ((mode & O_WRONLY) == O_WRONLY){
            DLOG("---file is open in O_WRONLY mode in watdfs_cli_read function, you have no permission for read it---");
            return -EBADF; //reading from a descriptor open only for writing
        }

        else if ((mode & O_RDWR) == O_RDWR){
            ret = pread(fh, buf, size, offset);
            if(ret < 0){
                DLOG("---failed to read file locally in watdfs_cli_read function %d", ret);
                fxn_ret = -errno;
            }
            else{ //if pread was succesfully, set fxn_ret to the number of bytes read
                fxn_ret = ret;
            }

            return fxn_ret; 
        }

        else if ((mode & O_RDONLY)  == O_RDONLY){
            //check if the file is fresh
            int freshness_ret = freshness_check((void *)userdata, path);

            if(freshness_ret == 0){//file is not fresh
                int download_ret = download_from_server((void *)userdata, path);
                //update Tc
                //gd->openFiles[str_path].Tc = time(0);
                if(download_ret < 0){
                    DLOG("---failed to download file from the server in watdfs_cli_read function %d", download_ret);
                    fxn_ret = download_ret;
                }
            }
            ret = pread(fh, buf, size, offset);
            if(ret < 0){
                DLOG("---failed to read file locally in watdfs_cli_read function %d", ret);
                fxn_ret = -errno;
            }
            else{ //if pread was succesfully, set fxn_ret to the number of bytes read
                fxn_ret = ret;
            }

            return fxn_ret;
        }

    }
}


int watdfs_cli_write(void *userdata, const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_write called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_cli_file_path (cli_file_path);
    string str_path (path);

// 1: check if the file is not open on the client
    if(!check_file_is_open((void *)userdata, path)){ //file is not open
        return -EBADF; //this file descriptor has been closed
    }


    else{ // file is open

        //get the file fh
        int fh = (gd->openFiles)[str_path].client_info->fh;

        //get the file open mode
        int mode = (gd->openFiles)[str_path].open_mode;
        if ((mode & O_RDONLY) == O_RDONLY){ //file is open in O_RDONLY mode
            DLOG("---file is open in O_RDONLY mode in watdfs_cli_write function, you have no permission for write on it---");
            return -EMFILE;
        }
        else{// file is opne in write mode
            ret = pwrite(fh, buf, size, offset);
            if(ret < 0){
                DLOG("---failed to write file locally in watdfs_cli_write function %d", ret);
                fxn_ret = -errno;
            }
            else{ //if pwrite was succesfully, set fxn_ret to the number of bytes written
                fxn_ret = ret;
            }

            //check if file is fresh
            int freshness_ret = freshness_check((void *)userdata, path);
            if(freshness_ret == 0){//file is not fresh
                int upload_ret = upload_to_server((void *)userdata, path);
                //update Tc
                //gd->openFiles[str_path].Tc = time(0);
                //if(upload_ret < 0){
                //    DLOG("---failed to upload file to the server in watdfs_cli_write function %d", upload_ret);
                //    fxn_ret = upload_ret;
                //}   
            }

            return fxn_ret;
        }

    }

}


int watdfs_cli_truncate(void *userdata, const char *path, off_t newsize) {
    DLOG("---watdfs_cli_truncate called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_cli_file_path (cli_file_path);
    string str_path (path);

// 1: check if the file is not open on the client
    if (!check_file_is_open((void *)userdata, path)){
        struct fuse_file_info *fi;
        fi->flags = O_WRONLY;
        int cli_open = watdfs_cli_open((void *)userdata, path, fi);
        if(cli_open < 0){
            DLOG("---failed to open file with watdfs_cli_open in watdfs_cli_truncate function %d", cli_open);
            if(cli_open == -EACCES){
                DLOG("---file is open in O_WRONLY mode, you have no permission for write on it");
            }

            fxn_ret = cli_open;
        }
        ret = truncate(cli_file_path, newsize);
        if(ret < 0){
            DLOG("---failed to truncate file locally in watdfs_cli_truncate function %d", ret);
            fxn_ret = -errno;
        }
        //freshness check after applying truncate
        if(freshness_check((void *)userdata, path) == 0){
            int upload = upload_to_server((void *)userdata, path);
            //update Tc
            //gd->openFiles[str_path].Tc = time(0);
            if(upload < 0){
                DLOG("---failed to upload file to the server in watdfs_cli_truncate function %d", upload);
                fxn_ret = upload;
            }
        }
    //TODO: close the open file with close or release
        int cli_close = watdfs_cli_release((void *)userdata, path, fi);
        if(cli_close < 0){
            DLOG("---failed to close file with watdfs_cli_release in watdfs_cli_truncate function %d", cli_close);
            fxn_ret = cli_close;
        }

        delete fi;
        
    }

    else{ //file is already open in client side
        int open_mode = gd->openFiles[str_path].open_mode;
        if ((open_mode & O_RDONLY ) == O_RDONLY){//flag is O_RDONLY
            DLOG("---file is open in O_RDONLY mode in watdfs_cli_truncate, so cant apply truncate---");
            delete cli_file_path;
            return -EMFILE;
        }
        else{ //file is open in write mode
            ret = truncate(cli_file_path, newsize);
            if(ret < 0){
                DLOG("---failed to truncate file locally in watdfs_cli_truncate function %d", ret);
                fxn_ret = -errno;
                return fxn_ret;
            }
            //check freshness
            if(freshness_check((void *)userdata, path) == 0){ //file is not fresh
                int upload = upload_to_server((void *)userdata, path);
                //update Tc
                //gd->openFiles[str_path].Tc = time(0);
                if(upload < 0){
                    DLOG("---failed to upload file to the server in watdfs_cli_truncate function %d", upload);
                    fxn_ret = upload;
                }
            }
            DLOG("---file is fresh in watdfs_cli_truncate function---");
        }
    }


    delete cli_file_path;
    return fxn_ret;

}


int watdfs_cli_fsync(void *userdata, const char *path, struct fuse_file_info *fi) {
    DLOG("---watdfs_cli_fsync called for local operations----");
    int fxn_ret = 0;
    int ret = 0;

    struct globalUserdata *gd = (struct globalUserdata*) userdata;
    char *cli_file_path = get_cli_full_path(userdata, path);
    string str_path = string(cli_file_path);

// 1: check if the file is not open on the client
    if(!check_file_is_open((void *)userdata, cli_file_path)){
        DLOG("---file is not open in client side in watdfs_cli_fsync function, so cant apply fsync---");
        delete cli_file_path;
        return -EBADF;
    }
    else { //file is open in client side

        if(((gd->openFiles[str_path].open_mode) & O_RDONLY )== O_RDONLY){//flag is O_RDONLY
            DLOG("---file is open in O_RDONLY mode in watdfs_cli_fsync, so file won't be modified to apply fsync---");
            return -EMFILE;
        }
        else{ //file is open with write mode
            ret = fsync(gd->openFiles[str_path].client_info->fh); //descriptor of the open file
            if(ret < 0){
                DLOG("---failed to fsync file locally in watdfs_cli_fsync function %d", ret);
                fxn_ret = -errno;
            }
            //upload modified file to the server
            int upload = upload_to_server((void *)userdata, path);
            if(upload < 0){
                DLOG("---failed to upload file to the server in watdfs_cli_fsync function %d", upload);
                fxn_ret = upload;
            }
            //update file metadata
            struct stat *statbuf = new struct stat;
            ret = stat(cli_file_path, statbuf);
            if(ret < 0){
                DLOG("---failed to get file attributes locally in watdfs_cli_fsync function %d", ret);
                fxn_ret = ret;
                memset(statbuf, 0, sizeof(struct stat));
            }
            //update modification timestamp on the server

            struct timespec* ts;
            ts = new struct timespec[2];

            // Access times:
            ts[0].tv_sec = statbuf->st_atime;
            ts[0].tv_nsec = ((long)statbuf->st_atime) % 1000000000;

            // Modification times:
            ts[1].tv_sec = statbuf->st_mtime;
            ts[1].tv_nsec = ((long)statbuf->st_mtime) % 1000000000;


            int utimens_rpc = watdfs_rpc_utimensat((void *)userdata, path, ts);
            if(utimens_rpc < 0){
                fxn_ret = utimens_rpc;
                DLOG("---Failed to utimens file on the server in the upload_to_server function---");
            }

            delete []ts;
            delete statbuf; 
    
        }

    }
    
    delete cli_file_path;
    return fxn_ret;
}   


int watdfs_cli_utimensat(void* userdata, const char* path, const struct timespec ts[2]) {
    DLOG("---watdfs_cli_utimensat called for local operations----");
    int fxn_ret = 0;
    int ret = 0;
    int rpc_open;
    struct globalUserdata* gd = (struct globalUserdata*)userdata;
    char* cli_file_path = get_cli_full_path(userdata, path);
    string str_path =string(cli_file_path);
    struct stat* statbuf = new struct stat;
    DLOG("Path value before getat in download_from_server %s\n", path);
    int rpc_ret = watdfs_rpc_getattr((void*)userdata, path, statbuf);

    if (rpc_ret < 0) {
        ret = -errno;
        return ret;
    }
    struct tm* tm_a = localtime(&statbuf->st_atime);
    struct tm* tm_m = localtime(&statbuf->st_mtime);
    char buffer[80];
    strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", tm_a);
    DLOG("stat buff: %s\n", buffer);
    strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", tm_m);
    DLOG("stat buff: %s\n", buffer);
    
    struct timespec* ts_t;
    ts_t = new struct timespec[2];


    ts_t->tv_sec = statbuf->st_atime;
    ts_t->tv_nsec = ((long)statbuf->st_atime) % 1000000000;

    ts_t->tv_sec = statbuf->st_mtime;
    ts_t->tv_nsec = ((long)statbuf->st_mtime) % 1000000000;


    DLOG("---before if----");
    // 1: check if the file is not open on the client
    if (true/*check_file_is_open((void*)userdata, cli_file_path)*/) {
        if ((((gd->openFiles)[str_path].open_mode) & O_RDONLY) == O_RDONLY) {//flag is O_RDONLY
            DLOG("---file is open in O_RDONLY mode in watdfs_cli_utimensat, permission denied for utimensat---");
            return -EACCES;
        }

        else {//file is open with write flag
            ret = utimensat(AT_FDCWD, path, ts_t, 0);
            if (ret < 0) {
                DLOG("---failed to utimensat file locally in watdfs_cli_utimensat function %d", ret);
                fxn_ret = -errno;
            }
            //freshness check after applying utimensat
            if (freshness_check((void*)userdata, cli_file_path) == 0) { //file is not fresh
                //update Tc
                //gd->openFiles[str_path].Tc = time(0);
                //upload modified file to the server
                int upload = upload_to_server((void*)userdata, path);
                if (upload < 0) {
                    DLOG("---failed to upload file to the server in watdfs_cli_utimensat function %d", upload);
                    fxn_ret = upload;
                }
            }
        }
    }
    //2: file is not open in client side
    else {//file is not open in client side
        DLOG("beginning of else \n");

        struct fuse_file_info *fi = new struct fuse_file_info;

        fi->flags = O_WRONLY;
        DLOG("before open \n");
        rpc_open = watdfs_cli_open((void*)userdata, path, fi);
        if (rpc_open < 0) {
            fxn_ret = rpc_open;
        }
        DLOG("before utimensat \n");

        ret = utimensat(AT_FDCWD, path, ts_t, fi->flags);
        DLOG("after open \n");

        if (ret < 0) {
            DLOG("---failed to utimensat file locally in watdfs_cli_utimensat function %d", ret);
            fxn_ret = -errno;
        }
        //freshness check after applying utimensat
        if (freshness_check((void*)userdata, cli_file_path) == 0) { //file is not fresh
            //update Tc
            //gd->openFiles[str_path].Tc = time(0);
            //upload modified file to the server
            int upload = upload_to_server((void*)userdata, path);
            if (upload < 0) {
                DLOG("---failed to upload file to the server in watdfs_cli_utimensat function %d", upload);
                fxn_ret = upload;
            }
        }
        //release open file
        int rpc_close = watdfs_cli_release((void*)userdata, path, fi);
        if (rpc_close < 0) {
            fxn_ret = rpc_close;
        }

        delete fi;
    }
    delete cli_file_path;
    return fxn_ret;

}

int watdfs_cli_fgetattr(void* userdata, const char* path, struct stat* statbuf, struct fuse_file_info* fi) {

    return watdfs_cli_getattr(userdata, path, statbuf);
}
