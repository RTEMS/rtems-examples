#
#  RTEMS_MAKEFILE_PATH is typically set in an environment variable
#

PGM=${ARCH}/dl_obj-elf.exe
PRE=${ARCH}/dl_obj-elf.pre
MOD=${ARCH}/dl_module.o
SYM=${ARCH}/dl_obj-elf-sym.o

# C source names
CSRCS = init.c rtems_config.c dl-tar.c
COBJS = $(CSRCS:%.c=${ARCH}/%.o)

CLEAN_ADDITIONS += dl-tar.tar dl-tar.c dl-tar.h $(PRE) $(MOD) $(SYM)

include $(RTEMS_MAKEFILE_PATH)/Makefile.inc
include $(RTEMS_CUSTOM)
include $(PROJECT_ROOT)/make/leaf.cfg

OBJS = $(COBJS)
LINK_OBJS += $(SYM)

all:    ${ARCH} $(PGM)

$(MOD): dl_module.c
	$(COMPILE.c) -o $@ $<

dl-tar.tar: $(MOD)
	tar --format=ustar -C ${ARCH} -cf $@ dl_module.o

dl-tar.c dl-tar.h: dl-tar.tar
	rtems-bin2c -N dl_tar $< dl-tar

$(ARCH)/init.o: init.c dl-tar.h

$(ARCH)/dl-tar.o: dl-tar.c dl-tar.h

$(PRE): $(OBJS)
	$(LINK.c) $(CPU_CFLAGS) $(AM_CFLAGS) -o $@ $(OBJS)

$(ARCH)/dl_obj-elf-sym.c: $(PRE)
	rtems-syms -e -S $@ $<

$(SYM): $(ARCH)/dl_obj-elf-sym.c
	$(COMPILE.c) $(AM_CPPFLAGS) $(AM_CFLAGS) -o $@ $<

$(PGM): $(OBJS) $(SYM)
	$(make-exe)
