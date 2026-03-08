obj-m += video_driver.o
video_driver-objs := video_driver.o \
                    video_driver/chips/example_chip.o \
                    video_driver/monitor/monitor.o

KDIR := /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean