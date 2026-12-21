//
// Starter code for CS 454/654
// You SHOULD change this file
//

#include "watdfs_client.h"
#include "debug.h"
#include <sys/stat.h>
#include <sys/types.h>
#include <algorithm>
INIT_LOG

#include "rpc.h"

using namespace std;

// Remote access model: every function makes the RPC of the same name and keeps no state on the client.

// SETUP AND TEARDOWN
void *watdfs_cli_init(struct fuse_conn_info *conn, const char *path_to_cache,
                      time_t cache_interval, int *ret_code) {
    // `rpcClientInit` may fail, for example, if an incorrect port was exported.
    *ret_code = rpcClientInit();
    if (*ret_code < 0) {
        DLOG("--- rpcClientInit failed with %d ---", *ret_code);
    }

    // There is no state to share between the calls. The cache arguments are for A3.
    return nullptr;
}

void watdfs_cli_destroy(void *userdata) {
    rpcClientDestroy();
}

// GET FILE ATTRIBUTES
int watdfs_cli_getattr(void *userdata, const char *path, struct stat *statbuf) {
    // SET UP THE RPC CALL
    DLOG("watdfs_cli_getattr called for '%s'", path);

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
int watdfs_cli_mknod(void *userdata, const char *path, mode_t mode, dev_t dev) {
    // Called to create a file.
//##################ADDED
    DLOG("watdfs_cli_mknod called for '%s'", path);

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


int watdfs_cli_open(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Called during open.
    // You should fill in fi->fh.
    DLOG("watdfs_cli_open called for '%s'", path);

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


int watdfs_cli_release(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Called during close, but possibly asynchronously.
    DLOG("watdfs_cli_release called for '%s'", path);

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
int watdfs_cli_read(void *userdata, const char *path, char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    // Read size amount of data at offset of file into buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("watdfs_cli_read called for '%s'", path);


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


int watdfs_cli_write(void *userdata, const char *path, const char *buf, size_t size, off_t offset, struct fuse_file_info *fi) {
    // Write size amount of data at offset of file from buf.
    // Remember that size may be greater than the maximum array size of the RPC
    // library.
    DLOG("watdfs_cli_write called for '%s'", path);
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


int watdfs_cli_truncate(void *userdata, const char *path, off_t newsize) {
    // Change the file size to newsize.
    DLOG("watdfs_cli_truncate called for '%s'", path);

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


int watdfs_cli_fsync(void *userdata, const char *path, struct fuse_file_info *fi) {
    // Force a flush of file data.
    DLOG("watdfs_cli_fsync called for '%s'", path);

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
int watdfs_cli_utimensat(void *userdata, const char *path, const struct timespec ts[2]) {
    // Change file access and modification times.
    DLOG("watdfs_cli_utimensat called for '%s'", path);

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
