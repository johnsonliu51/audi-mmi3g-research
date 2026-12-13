/* SPDX-License-Identifier: GPL-3.0-only
 * Probe the volume before the project directory exists. No writes. */
#define _QNX_SOURCE 1
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
int main(void)
{
    const char *base="/mnt/efs-persist";
    struct stat persistent,alias;
    struct statvfs fs;
    unsigned long long bytes;
    if (lstat(base,&persistent) || !S_ISDIR(persistent.st_mode) ||
        stat("/HBpersistence",&alias) || persistent.st_dev!=alias.st_dev ||
        persistent.st_ino!=alias.st_ino) {
        puts("review_volume=unexpected");return 71;
    }
    if (statvfs(base,&fs) || !fs.f_frsize ||
        (fs.f_flag & ST_RDONLY) || access(base,W_OK)) {
        puts("review_volume=unavailable");return 72;
    }
    bytes=(unsigned long long)fs.f_bavail*fs.f_frsize;
    printf("review_available_kib=%lu\n",(unsigned long)(bytes/1024));
    return bytes<4UL*1024UL*1024UL ? 72 : 0;
}
