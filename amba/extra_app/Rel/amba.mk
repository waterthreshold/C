#DEPS(amba.mk) potd(jobserver): &&??generic-heade

PACKAGE_NAME = potd
PACKAGE_DEPS = generic-header
BIN_NAME = potd
LINKS    = potctl potval setmac setNtpSrv

INSTALL_TODIR_bin =  $(BIN_TARGETS) script/* /usr/local/bin
include $(ENV_MAKE_DIR)/inc.env.mk

.PHONY: all clean install


all:
	@echo "Build $(PACKAGE_NAME) Done."

include $(ENV_MAKE_DIR)/inc.app.mk

all: $(BIN_TARGETS)

clean: clean_objs
	@-rm -f $(BIN_TARGETS)
	@echo "Clean $(PACKAGE_NAME) Done."


install: install_todir_bin 
	@for lnk in $(LINKS); do \
	ln -sf $(ENV_INS_ROOT)/usr/local/bin/$(BIN_TARGETS) $(ENV_INS_ROOT)/usr/local/bin/$$lnk; \
	done
