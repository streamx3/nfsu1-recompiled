// Host OS calls that differ between Android/Linux and macOS. Android and Linux keep
// the calls the runtime always made; macOS (__APPLE__) gets its equivalents.
#pragma once
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <fcntl.h>
#include <pthread.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <sys/param.h>
#else
#include <sys/syscall.h>
#include <sys/uio.h>
#endif

// Kernel id of the calling thread, for logs and crash reports.
inline int hostThreadId(){
#if defined(__APPLE__)
    uint64_t id=0;pthread_threadid_np(nullptr,&id);return int(id);
#else
    return int(gettid());
#endif
}

// Copies this process's memory without faulting on a bad address. Signal-handler safe.
inline bool hostReadMemory(uintptr_t address,void* target,size_t bytes){
#if defined(__APPLE__)
    mach_vm_size_t copied=0;
    return mach_vm_read_overwrite(mach_task_self(),mach_vm_address_t(address),mach_vm_size_t(bytes),
        mach_vm_address_t(reinterpret_cast<uintptr_t>(target)),&copied)==KERN_SUCCESS&&copied==bytes;
#else
    iovec local{target,bytes},remote{reinterpret_cast<void*>(address),bytes};
    return process_vm_readv(getpid(),&local,1,&remote,1,0)==ssize_t(bytes);
#endif
}

// A read/write file with no name, gone with its last descriptor (close-on-exec).
inline int hostAnonymousFile(const char* name){
#if defined(__APPLE__)
    (void)name;
    const char* directory=std::getenv("TMPDIR");
    std::string path=directory&&*directory?directory:"/tmp";
    if(path.back()!='/')path+='/';
    path+="nfs-XXXXXX";
    int file=mkostemp(path.data(),O_CLOEXEC);
    if(file>=0)unlink(path.c_str());
    return file;
#else
    return int(syscall(__NR_memfd_create,name,1u /* MFD_CLOEXEC */));
#endif
}

// The path an open descriptor refers to, for log lines; false when unknown.
inline bool hostDescriptorPath(int descriptor,char* name,size_t bytes){
    if(!bytes)return false;
    name[0]=0;
#if defined(__APPLE__)
    char path[MAXPATHLEN];
    if(fcntl(descriptor,F_GETPATH,path)==-1)return false;
    std::snprintf(name,bytes,"%s",path);
    return true;
#else
    char link[64];std::snprintf(link,sizeof link,"/proc/self/fd/%d",descriptor);
    ssize_t length=::readlink(link,name,bytes-1);
    if(length<=0)return false;
    name[length]=0;
    return true;
#endif
}

// struct stat times: st_atim/st_mtim on Linux, st_atimespec/st_mtimespec on macOS.
inline const timespec& hostAccessTime(const struct stat& status){
#if defined(__APPLE__)
    return status.st_atimespec;
#else
    return status.st_atim;
#endif
}
inline const timespec& hostWriteTime(const struct stat& status){
#if defined(__APPLE__)
    return status.st_mtimespec;
#else
    return status.st_mtim;
#endif
}

#if defined(__APPLE__)
// macOS has no SOCK_NONBLOCK/SOCK_CLOEXEC: set both after creation. Keeps the errno
// of the call that failed.
inline int hostSocketFlags(int descriptor,bool nonBlocking){
    if(descriptor<0)return descriptor;
    int flags=nonBlocking?fcntl(descriptor,F_GETFL):0;
    if(fcntl(descriptor,F_SETFD,FD_CLOEXEC)==-1||flags==-1||(nonBlocking&&fcntl(descriptor,F_SETFL,flags|O_NONBLOCK)==-1)){
        int saved=errno;::close(descriptor);errno=saved;return -1;
    }
    return descriptor;
}
#endif

// socket() with close-on-exec, and non-blocking unless asked otherwise.
inline int hostSocket(int domain,int type,int protocol,bool nonBlocking=true){
#if defined(__APPLE__)
    return hostSocketFlags(::socket(domain,type,protocol),nonBlocking);
#else
    return ::socket(domain,type|SOCK_CLOEXEC|(nonBlocking?SOCK_NONBLOCK:0),protocol);
#endif
}

// accept() returning a non-blocking, close-on-exec socket.
inline int hostAccept(int listener,sockaddr* peer,socklen_t* length){
#if defined(__APPLE__)
    return hostSocketFlags(::accept(listener,peer,length),true);
#else
    return ::accept4(listener,peer,length,SOCK_NONBLOCK|SOCK_CLOEXEC);
#endif
}
