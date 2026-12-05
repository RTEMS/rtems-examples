include $(RTEMS_MAKEFILE_PATH)/Makefile.inc
include $(RTEMS_CUSTOM)
include $(RTEMS_SHARE)/make/directory.cfg

SUBDIRS=classic_api posix_api hello led misc ticker file_io \
  filesystem benchmarks gdb

# Monitor Specific Examples
SUBDIRS += uboot

# Language Specific Examples
SUBDIRS += cxx c11

# Dynamic Loader Examples (only on architectures with libdl support)
ifneq (,$(wildcard $(RTEMS_MAKEFILE_PATH)/lib/include/rtems/rtl/rtl.h))
SUBDIRS += dynamic_loader
endif
