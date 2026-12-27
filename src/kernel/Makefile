obj-m := tuxedo_keyboard.o \
         clevo_wmi.o \
         clevo_acpi.o \
         tuxedo_io/tuxedo_io.o \
         uniwill_wmi.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install:
	$(MAKE) -C $(KDIR) M=$(PWD) modules_install
