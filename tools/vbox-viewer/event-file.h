/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Dean Howell. Original SPEC-0098 event journal. */
#ifndef CLASSICK_VIEW_EVENT_FILE_H
#define CLASSICK_VIEW_EVENT_FILE_H
#include <windows.h>
/* CREATE_NEW is required: some Windows C runtimes reject fopen's x mode. */
static inline HANDLE cs_view_file_open(const char *path)
{
    return CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,
                       FILE_ATTRIBUTE_NORMAL,NULL);
}
static inline int cs_view_file_write(HANDLE file,const char *bytes,DWORD count)
{
    DWORD written=0;
    return file!=INVALID_HANDLE_VALUE && bytes && count &&
        WriteFile(file,bytes,count,&written,NULL) && written==count &&
        FlushFileBuffers(file);
}
static inline int cs_view_file_close(HANDLE file)
{return file!=INVALID_HANDLE_VALUE && CloseHandle(file);}
#endif
