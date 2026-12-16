/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original Windows file regression; no GUI. */
#include "../tools/vbox-viewer/event-file.h"
#include <stdio.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(void)
{
    char path[128],bytes[32]={0};DWORD got=0;HANDLE writer,reader,duplicate;
    const char first[]="first\n",second[]="second\n";
    CHECK(snprintf(path,sizeof path,"viewer-events-%lu-%llu.tmp",
        (unsigned long)GetCurrentProcessId(),(unsigned long long)GetTickCount64())>0);
    writer=cs_view_file_open(path);CHECK(writer!=INVALID_HANDLE_VALUE);
    CHECK(cs_view_file_write(writer,first,sizeof first-1));
    duplicate=cs_view_file_open(path);CHECK(duplicate==INVALID_HANDLE_VALUE);
    CHECK(GetLastError()==ERROR_FILE_EXISTS);
    reader=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
                       OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(reader!=INVALID_HANDLE_VALUE);
    CHECK(ReadFile(reader,bytes,sizeof bytes,&got,NULL));
    CHECK(got==sizeof first-1&&!memcmp(bytes,first,got));
    CHECK(cs_view_file_write(writer,second,sizeof second-1));
    CHECK(ReadFile(reader,bytes,sizeof bytes,&got,NULL));
    CHECK(got==sizeof second-1&&!memcmp(bytes,second,got));
    CHECK(cs_view_file_close(writer));CHECK(CloseHandle(reader));
    duplicate=cs_view_file_open(path);CHECK(duplicate==INVALID_HANDLE_VALUE);
    CHECK(GetLastError()==ERROR_FILE_EXISTS);
    reader=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL,NULL);
    CHECK(reader!=INVALID_HANDLE_VALUE);
    CHECK(ReadFile(reader,bytes,sizeof bytes,&got,NULL));
    CHECK(got==13&&!memcmp(bytes,"first\nsecond\n",13));
    CHECK(CloseHandle(reader));CHECK(DeleteFileA(path));
    CHECK(!cs_view_file_write(INVALID_HANDLE_VALUE,first,sizeof first-1));
    printf("%u event-file checks passed; no GUI or VM\n",checks);return 0;
}
