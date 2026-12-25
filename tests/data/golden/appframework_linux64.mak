ifneq "$(LINUX_TOOLS_PATH)" ""
TOOL_PATH = $(LINUX_TOOLS_PATH)/
endif

NAME=appframework
SRCROOT=..
TARGET_PLATFORM=linux64
TARGET_PLATFORM_EXT=
USE_VALVE_BINDIR=0
PWD:=$(shell $(TOOL_PATH)pwd)
PROJECT_DEPENDENCIES =

# If no configuration is specified, "release" will be used.
ifeq "$(CFG)" ""
	CFG = release
endif

#
#
# CFG=debug
#
#

ifeq "$(CFG)" "debug"

GCC_ExtraCompilerFlags=
GCC_ExtraLinkerFlags=
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DDEBUG -D_DEBUG -DGNUC -DPOSIX -D_DLL_EXT=64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -D_XM_SSE3_INTRINSICS_ -D_XM_SSE4_INTRINSICS_ -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/appframework" -D_DLL_EXT=64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL ../thirdparty/SDL 
CONFTYPE=lib
GAMEOUTPUTFILE=../lib/public/linux64/appframework64.a
TARGETCOPIES=
OUTPUTFILE=appframework64.a


POSTBUILDCOMMAND=IF NOT EXIST "$OUTBINDIR" MKDIR "$OUTBINDIR"
COPY 13OUTDIR/SDL3.dll $OUTBINDIR/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb $OUTBINDIR/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/filesystem_init.cpp \
    AppSystemGroup.cpp \
    posixapp.cpp \
    sdlmgr.cpp \


LIBFILES = \


LIBFILENAMES = \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/filesystem_init.P
endif

$(OBJ_DIR)/filesystem_init.o : $(abspath ../public/filesystem_init.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/AppSystemGroup.P
endif

$(OBJ_DIR)/AppSystemGroup.o : $(abspath AppSystemGroup.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/posixapp.P
endif

$(OBJ_DIR)/posixapp.o : $(abspath posixapp.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/sdlmgr.P
endif

$(OBJ_DIR)/sdlmgr.o : $(abspath sdlmgr.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=debug)



#
#
# CFG=release
#
#

ifeq "$(CFG)" "release"

GCC_ExtraCompilerFlags=
GCC_ExtraLinkerFlags=
GCC_CustomVersionScript=
EntryPoint=
IgnoreAllDefaultLibraries=no
BufferSecurityCheck=Yes
SymbolVisibility=hidden
TreatWarningsAsErrors=false
OptimizerLevel=-gdwarf-4 -g2 $(OptimizerLevel_CompilerSpecific)
SystemLibraries=
DLL_EXT=64.so
SYM_EXT=.dbg
FORCEINCLUDES= 
DEFINES= -DVPC -DNDEBUG -DGNUC -DPOSIX -D_DLL_EXT=64.so -D_LINUX -DLINUX -DPLATFORM_64BITS -DPOSIX -D_POSIX -DBINK_VIDEO -DGL_GLEXT_PROTOTYPES -DDX_TO_GL_ABSTRACTION -DUSE_SDL -DDEV_BUILD -DFRAME_POINTER_OMISSION_DISABLED -D_XM_SSE3_INTRINSICS_ -D_XM_SSE4_INTRINSICS_ -D_EXTERNAL_DLL_EXT=.so -DVPCGAMECAPS=VALVE -DPROJECTDIR="@ROOT@/appframework" -D_DLL_EXT=64.so -DSOURCE1=1 -DVPCGAME=valve -D_LINUX=1 -D_POSIX=1 -DLINUX=1 -DPOSIX=1 
INCLUDEDIRS += ../common ../public ../public/tier0 ../public/tier1 ../thirdparty/SDL ../thirdparty/SDL 
CONFTYPE=lib
GAMEOUTPUTFILE=../lib/public/linux64/appframework64.a
TARGETCOPIES=
OUTPUTFILE=appframework64.a


POSTBUILDCOMMAND=IF NOT EXIST "$OUTBINDIR" MKDIR "$OUTBINDIR"
COPY 13OUTDIR/SDL3.dll $OUTBINDIR/SDL3.dll
IF ERRORLEVEL 1 GOTO BuildEventFailed
IF EXIST 13OUTDIR/SDL3.pdb COPY 13OUTDIR/SDL3.pdb $OUTBINDIR/SDL3.pdb
IF ERRORLEVEL 1 GOTO BuildEventFailed




CPPFILES= \
    ../public/filesystem_init.cpp \
    AppSystemGroup.cpp \
    posixapp.cpp \
    sdlmgr.cpp \


LIBFILES = \


LIBFILENAMES = \



OTHER_DEPENDENCIES = \


-include $(OBJ_DIR)/_other_deps.P


# Include the base makefile now.
include $(SRCROOT)/devtools/makefile_base_posix.mak



ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/filesystem_init.P
endif

$(OBJ_DIR)/filesystem_init.o : $(abspath ../public/filesystem_init.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/AppSystemGroup.P
endif

$(OBJ_DIR)/AppSystemGroup.o : $(abspath AppSystemGroup.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/posixapp.P
endif

$(OBJ_DIR)/posixapp.o : $(abspath posixapp.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)

ifneq (clean, $(findstring clean, $(MAKECMDGOALS)))
-include $(OBJ_DIR)/sdlmgr.P
endif

$(OBJ_DIR)/sdlmgr.o : $(abspath sdlmgr.cpp) $(PWD)/appframework_linux64.mak $(SRCROOT)/devtools/makefile_base_posix.mak $(OTHER_DEPENDENCIES)
	$(PRE_COMPILE_FILE)
	$(COMPILE_FILE) $(POST_COMPILE_FILE)


endif # (CFG=release)



