# VPC MASTER MAKEFILE

# Disable built-in rules/variables. We don't depend on them, and they slow down make processing.
MAKEFLAGS += --no-builtin-rules --no-builtin-variables
ifeq ($(MAKE_VERBOSE),)
MAKEFLAGS += --no-print-directory
endif

ifneq "$(LINUX_TOOLS_PATH)" ""
    TOOL_PATH = $(LINUX_TOOLS_PATH)/
    SHELL := $(TOOL_PATH)bash
else
    SHELL := /bin/bash
endif
ifndef NO_CHROOT
    export CHROOT_NAME ?= $(subst /,_,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))amd64
    RUNTIME_NAME ?= steamrt_scout_amd64
    CHROOT_PERSONALITY ?= linux
    CHROOT_CONF := /etc/schroot/chroot.d/$(CHROOT_NAME).conf
    CHROOT_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/tools/runtime/linux)

    export MAKE_CHROOT = 1
    ifneq ("$(SCHROOT_CHROOT_NAME)", "$(CHROOT_NAME)")
        SHELL := schroot --chroot $(CHROOT_NAME) -- /bin/bash
    endif
endif

ECHO = $(TOOL_PATH)echo
ETAGS = $(TOOL_PATH)etags
FIND = $(TOOL_PATH)find
UNAME = $(TOOL_PATH)uname
XARGS = $(TOOL_PATH)xargs

# to control parallelism, set the MAKE_JOBS environment variable
ifeq ($(strip $(MAKE_JOBS)),)
    ifeq ($(shell $(UNAME)),Darwin)
        CPUS := $(shell /usr/sbin/sysctl -n hw.ncpu)
    endif
    ifeq ($(shell $(UNAME)),Linux)
        CPUS := $(shell $(TOOL_PATH)grep processor /proc/cpuinfo | $(TOOL_PATH)wc -l)
    endif
    MAKE_JOBS := $(CPUS)
endif

ifeq ($(strip $(MAKE_JOBS)),)
    MAKE_JOBS := 8
endif

# make VALVE_NO_PROJECT_DEPS 1 or empty (so VALVE_NO_PROJECT_DEPS=0 works as expected)
ifeq ($(strip $(VALVE_NO_PROJECT_DEPS)),1)
	VALVE_NO_PROJECT_DEPS := 1
else
	VALVE_NO_PROJECT_DEPS :=
endif

# make VALVE_NO_PROJECT_DEPS 1 or empty (so VALVE_NO_PROJECT_DEPS=0 works as expected)
ifeq ($(strip $(VALVE_NO_PROJECT_DEPS)),1)
	VALVE_NO_PROJECT_DEPS := 1
else
	VALVE_NO_PROJECT_DEPS :=
endif

# All projects (default target)
all: $(CHROOT_CONF)
	$(MAKE) -f $(lastword $(MAKEFILE_LIST)) -j$(MAKE_JOBS) all-targets

all-targets : vstdlib appframework launcher_main 


# Individual projects + dependencies

vstdlib : $(if $(VALVE_NO_PROJECT_DEPS),,$(CHROOT_CONF) )
	@echo "Building: vstdlib"
	@+cd @ROOT@/vstdlib && $(MAKE) -f vstdlib_linux64.mak $(SUBMAKE_PARAMS) $(CLEANPARAM)

appframework : $(if $(VALVE_NO_PROJECT_DEPS),,$(CHROOT_CONF) )
	@echo "Building: appframework"
	@+cd @ROOT@/appframework && $(MAKE) -f appframework_linux64.mak $(SUBMAKE_PARAMS) $(CLEANPARAM)

launcher_main : $(if $(VALVE_NO_PROJECT_DEPS),,$(CHROOT_CONF) )
	@echo "Building: launcher_main"
	@+cd @ROOT@/launcher_main && $(MAKE) -f launcher_main_linux64.mak $(SUBMAKE_PARAMS) $(CLEANPARAM)

# this is a bit over-inclusive, but the alternative (actually adding each referenced c/cpp/h file to
# the tags file) seems like more work than it's worth.  feel free to fix that up if it bugs you. 
TAGS:
	@rm -f TAGS
	@$(FIND) @ROOT@/vstdlib -name '*.cpp' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/vstdlib -name '*.h' -print0 | $(XARGS) -0 $(ETAGS) --language=c++ --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/vstdlib -name '*.c' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/appframework -name '*.cpp' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/appframework -name '*.h' -print0 | $(XARGS) -0 $(ETAGS) --language=c++ --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/appframework -name '*.c' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/launcher_main -name '*.cpp' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/launcher_main -name '*.h' -print0 | $(XARGS) -0 $(ETAGS) --language=c++ --declarations --ignore-indentation --append
	@$(FIND) @ROOT@/launcher_main -name '*.c' -print0 | $(XARGS) -0 $(ETAGS) --declarations --ignore-indentation --append



# Mark all the projects as phony or else make will see the directories by the same name and think certain targets 

.PHONY: TAGS showtargets regen showregen clean cleantargets cleanandremove relink vstdlib appframework launcher_main 



# The standard clean command to clean it all out.

clean: 
	@$(MAKE) -f $(lastword $(MAKEFILE_LIST)) -j$(MAKE_JOBS) all-targets CLEANPARAM=clean



# clean targets, so we re-link next time.

cleantargets: 
	@$(MAKE) -f $(lastword $(MAKEFILE_LIST)) -j$(MAKE_JOBS) all-targets CLEANPARAM=cleantargets



# p4 edit and remove targets, so we get an entirely clean build.

cleanandremove: 
	@$(MAKE) -f $(lastword $(MAKEFILE_LIST)) -j$(MAKE_JOBS) all-targets CLEANPARAM=cleanandremove



#relink

relink: cleantargets 
	@$(MAKE) -f $(lastword $(MAKEFILE_LIST)) -j$(MAKE_JOBS) all-targets



# Here's a command to list out all the targets


showtargets: 
	@$(ECHO) '-------------------' && \
	$(ECHO) '----- TARGETS -----' && \
	$(ECHO) '-------------------' && \
	$(ECHO) 'clean' && \
	$(ECHO) 'regen' && \
	$(ECHO) 'showregen' && \
	$(ECHO) 'vstdlib' && \
	$(ECHO) 'appframework' && \
	$(ECHO) 'launcher_main'



# Here's a command to regenerate this makefile


regen: 
	


# Here's a command to list out all the targets


showregen: 
	@$(ECHO) 

ifdef CHROOT_CONF
$(CHROOT_CONF): $(CHROOT_DIR)/$(RUNTIME_NAME)/timestamp
$(CHROOT_CONF): SHELL = /bin/bash
$(CHROOT_DIR)/$(RUNTIME_NAME)/timestamp: $(CHROOT_DIR)/$(RUNTIME_NAME).tar.xz
	@echo "Configuring schroot at $(CHROOT_DIR) (requires sudo)"
	sudo $(CHROOT_DIR)/configure_runtime.sh ${CHROOT_NAME} $(RUNTIME_NAME) $(CHROOT_PERSONALITY)
endif
