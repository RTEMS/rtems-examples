/* SPDX-License-Identifier: BSD-2-Clause */

/*
 * Copyright 2026 On-Line Applications Research Corporation (OAR)
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
 * LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
 * INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
 * ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
 * POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * RTEMS Dynamic Loader (libdl / RTL) example for ELF objects.
 *
 * Unpacks an embedded tar filesystem containing a relocatable ELF object
 * (/dl_module.o), dynamically loads it with dlopen(), checks for unresolved
 * symbols, invokes rtems_main() via dlsym(), and unloads it with dlclose().
 */

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#include <rtems.h>
#include <rtems/imfs.h>

#include "dl-tar.h"

typedef int (*module_entry_t)(int argc, const char *argv[]);

static const char *call_args[] = {
  "Hello",
  "from",
  "RTEMS Dynamic Loader"
};

rtems_task Init(rtems_task_argument ignored)
{
  void           *handle;
  module_entry_t  entry;
  int             unresolved = 0;
  int             ret;
  int             argc = (int)(sizeof(call_args) / sizeof(call_args[0]));

  (void) ignored;

  printf("\n\n*** DYNAMIC LOADER EXAMPLE (ELF OBJECT) ***\n");

  ret = rtems_tarfs_load("/", (void *) dl_tar, (size_t) dl_tar_size);
  if (ret != 0) {
    printf("rtems_tarfs_load failed: %d\n", ret);
    exit(1);
  }

  printf("Loading /dl_module.o...\n");
  handle = dlopen("/dl_module.o", RTLD_NOW | RTLD_GLOBAL);
  if (handle == NULL) {
    printf("dlopen failed: %s\n", dlerror());
    exit(1);
  }

  if (dlinfo(handle, RTLD_DI_UNRESOLVED, &unresolved) < 0) {
    printf("dlinfo failed: %s\n", dlerror());
    dlclose(handle);
    exit(1);
  }

  if (unresolved != 0) {
    printf("Module has unresolved external symbols\n");
    dlclose(handle);
    exit(1);
  }

  printf("Module loaded at handle %p\n", handle);

  entry = (module_entry_t) dlsym(handle, "rtems_main");
  if (entry == NULL) {
    printf("dlsym(\"rtems_main\") failed: %s\n", dlerror());
    dlclose(handle);
    exit(1);
  }

  ret = entry(argc, call_args);
  printf("rtems_main returned %d (expected %d)\n", ret, argc);
  if (ret != argc) {
    printf("Unexpected return value from dynamically loaded module\n");
    dlclose(handle);
    exit(1);
  }

  if (dlclose(handle) < 0) {
    printf("dlclose failed: %s\n", dlerror());
    exit(1);
  }

  printf("Module unloaded cleanly\n");
  printf("*** END OF DYNAMIC LOADER EXAMPLE (ELF OBJECT) ***\n");
  exit(0);
}
