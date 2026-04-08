PVM_ROOT   ?= /opt/pvm3
PVM_ARCH   := $(shell $(PVM_ROOT)/lib/pvmgetarch)
PVM_INC    := $(PVM_ROOT)/include
PVM_LIB    := $(PVM_ROOT)/lib/$(PVM_ARCH)
PVM_BINDIR := $(PVM_ROOT)/bin/$(PVM_ARCH)

CC      = gcc
CFLAGS  = -Wall -O2 -I$(PVM_INC) -I/usr/include/tirpc
LDFLAGS = -L$(PVM_LIB) -lpvm3 -ltirpc -lm

TARGET  = pvm_demo

.PHONY: all install clean

all: $(TARGET)

$(TARGET): pvm_demo.c
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

# Copy binary to PVM search path so pvm_spawn can find it
install: $(TARGET)
	cp $(TARGET) $(PVM_BINDIR)/$(TARGET)
	@echo "Installed $(TARGET) -> $(PVM_BINDIR)/$(TARGET)"

clean:
	rm -f $(TARGET)
