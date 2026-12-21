// libwatdfsmain.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
// #include "watdfs_client.h"
// #include "debug.h"
#include <sys/stat.h>
#include <sys/types.h>
// #include "rw_lock.h"
// #include "fuse.h"
// #include <immintrin.h>
// #include <dlfcn.h>
//INIT_LOG

// #include "rpc.h"
#include <map>
#include<string>
// #include <fcntl.h>
// #include "rpcCall.cpp"

#include <iostream>
using namespace std;

int test(int a)
{
    printf("test a address is: %p\n", (void*) &a);
    return 0;
}
int main()
{
    //std::cout << "Hello World!\n";

    string s = "/tmp/ali/server/27";
	const char* path = s.data();
    struct stat* statbuf= new struct stat[1];
    statbuf[0].st_atime = 0;
    statbuf[0].st_mtime = 0;
    printf("begin\n");
    int test_ret = stat(path, statbuf);
    printf("return value:%d\n", test_ret);
    struct tm* tm_a = localtime(&statbuf->st_atime);
    struct tm* tm_m = localtime(&statbuf->st_mtime);
    char buffer[80];
    strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", tm_a);
    printf("stat buff: %s\n", buffer);
    strftime(buffer, 80, "%Y-%m-%d %H:%M:%S", tm_m);
    printf("stat buff: %s\n", buffer);
    int a = 5;
    printf("main a address is: %p\n", (void*) &a);
    test(a);



    return test_ret;

}

// Run program: Ctrl + F5 or Debug > Start Without Debugging menu
// Debug program: F5 or Debug > Start Debugging menu

// Tips for Getting Started: 
//   1. Use the Solution Explorer window to add/manage files
//   2. Use the Team Explorer window to connect to source control
//   3. Use the Output window to see build output and other messages
//   4. Use the Error List window to view errors
//   5. Go to Project > Add New Item to create new code files, or Project > Add Existing Item to add existing code files to the project
//   6. In the future, to open this project again, go to File > Open > Project and select the .sln file
