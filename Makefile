# Packages of the LLVM toolchain in this tree.
#
#   make deb           on Ubuntu, write
#                      build-dist/llvm-tricore-ubuntu<release>[-TAG]~git<date>.<commit>[.dirty].deb
#   make win           in an MSYS2 CLANG64 shell, write the self-extracting
#                      build-dist/llvm-tricore-windows-x64[-TAG]~git<date>.<commit>[.dirty].exe
#   make package-test  test the filename rules
#
# The packages hold clang, lld and the LLVM binutils. They install to
# /opt/tricore_toolchain and C:\tricore_toolchain and do not touch PATH.
# If several tags are on the commit, select one with PKG_TAG=<tag>.
#
# Needed for make deb:
#   apt install build-essential cmake ninja-build python3 zlib1g-dev
# Needed for make win:
#   pacman -S git make mingw-w64-clang-x86_64-{clang,lld,cmake,ninja,python,nsis}
# LLVM needs CMake 3.31; Ubuntu 24.04 has an older one. ccache is used if found.
#
# make deb distributes the compiling with distcc when distcc is installed and
# has a host other than this one, in DISTCC_HOSTS, ~/.distcc/hosts or
# /etc/distcc/hosts. It then compiles with clang-21, which this machine and
# each host need; a file that a host cannot compile is compiled here.
# DISTCC_CC and DISTCC_CXX name another compiler.
#
# Each run stages into a new folder in the build tree. To start afresh or to
# free the space, delete build-deb, build-win and build-dist.

NAME := llvm-tricore

# LLVM backends to build. This tree has no TriCore backend yet, so the tools
# only generate code for the host. Once llvm/lib/Target has one, name it here.
LLVM_TARGETS ?= host

# A native Windows program does not understand the /c/... paths of MSYS2.
ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))
ifdef MSYSTEM
ROOT := $(shell cygpath -m '$(ROOT)')
endif

# Git ignores all of these (/build*), so one package does not make the
# worktree dirty for the next one.
DIST      := $(ROOT)/build-dist
DEB_BUILD ?= $(ROOT)/build-deb
WIN_BUILD ?= $(ROOT)/build-win

DEB_PREFIX     := /opt/tricore_toolchain
DEB_MAINTAINER ?= $(shell git -C '$(ROOT)' log -1 --format='%cn <%ce>')
# The Ubuntu release, or the one a derivative such as Linux Mint is based on.
DEB_DISTRO     ?= $(shell if [ -f /etc/upstream-release/lsb-release ]; then \
	. /etc/upstream-release/lsb-release; echo "$$DISTRIB_ID$$DISTRIB_RELEASE"; \
	else . /etc/os-release; echo "$$ID$$VERSION_ID"; fi | tr A-Z a-z)

PACKAGE_NAME := '$(ROOT)/packaging/package-name' '$(ROOT)'
LLVM_VERSION = $(shell sed -n 's/^ *set(LLVM_VERSION_\(MAJOR\|MINOR\|PATCH\) \([0-9]*\))/\2/p' \
	'$(ROOT)/cmake/Modules/LLVMVersion.cmake' | paste -sd.)

COMPONENTS := clang;clang-resource-headers;lld;llvm-ar;llvm-ranlib;llvm-nm;llvm-objdump;llvm-objcopy;llvm-strip;llvm-size;llvm-readobj;llvm-readelf;llvm-strings;llvm-cxxfilt;llvm-symbolizer;llvm-addr2line;llvm-dwarfdump;llvm-mc;llc;opt

CCACHE := $(shell command -v ccache 2>/dev/null)
# No precompiled headers: with clang, distcc cannot send a file that uses one to
# a host, and ccache does not keep its result.
# --fresh: with a changed compiler, CMake would drop the cache of an existing
# build tree and every argument below with it. Object files are kept.
CMAKE_ARGS := --fresh -G Ninja \
	-DCMAKE_BUILD_TYPE=Release \
	-DLLVM_ENABLE_PROJECTS='clang;lld' \
	-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON \
	-DCLANG_ENABLE_CIR=OFF \
	-DLLVM_TARGETS_TO_BUILD='$(LLVM_TARGETS)' \
	-DLLVM_DISTRIBUTION_COMPONENTS='$(COMPONENTS)' \
	-DLLVM_INCLUDE_TESTS=OFF -DLLVM_INCLUDE_EXAMPLES=OFF \
	-DLLVM_INCLUDE_BENCHMARKS=OFF -DLLVM_INCLUDE_DOCS=OFF \
	-DLLVM_ENABLE_LIBXML2=OFF -DLLVM_ENABLE_LIBEDIT=OFF \
	-DLLVM_ENABLE_ZSTD=OFF \
	$(if $(CCACHE),-DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache)

# distcc hosts, without those that only name this machine.
DISTCC_REMOTE := $(filter-out localhost localhost/% 127.0.0.1 127.0.0.1/% --%,$(shell distcc --show-hosts 2>/dev/null))
ifneq ($(DISTCC_REMOTE),)
# ccache looks first, and distcc gets what it does not have.
ifneq ($(CCACHE),)
deb: export CCACHE_PREFIX = distcc
else
DISTCC_ARGS := -DCMAKE_C_COMPILER_LAUNCHER=distcc -DCMAKE_CXX_COMPILER_LAUNCHER=distcc
endif
# A name with a version stops a host from using another compiler as plain c++.
# -j counts the slots of every host, so what runs only here is limited apart.
DISTCC_CC  ?= clang-21
DISTCC_CXX ?= clang++-21
DISTCC_ARGS += -DCMAKE_C_COMPILER=$(DISTCC_CC) -DCMAKE_CXX_COMPILER=$(DISTCC_CXX) \
	-DLLVM_PARALLEL_LINK_JOBS=$(shell nproc) -DLLVM_PARALLEL_TABLEGEN_JOBS=$(shell nproc)
DEB_JOBS := -j $(shell distcc -j)
endif

.PHONY: help deb win package-test

help:
	@sed -n '/^#   make/,/^#$$/s/^# *//p' '$(ROOT)/Makefile'

# The name comes first: it fails at once if Git cannot supply it, and it
# describes the sources as they were when the build began.
deb:
	@command -v dpkg-shlibdeps >/dev/null || { echo "make deb: needs dpkg-dev, so a Debian or Ubuntu host" >&2; exit 1; }
	set -eu; \
	deb=$$($(PACKAGE_NAME) '$(NAME)-$(DEB_DISTRO)' deb); \
	stamp=$$($(PACKAGE_NAME)); \
	mkdir -p '$(DIST)' '$(DEB_BUILD)/debian'; \
	stage=$$(mktemp -d '$(DEB_BUILD)/stage.XXXXXX'); \
	cmake -S '$(ROOT)/llvm' -B '$(DEB_BUILD)' $(CMAKE_ARGS) \
	  -DCMAKE_INSTALL_PREFIX='$(DEB_PREFIX)' -DLLVM_ENABLE_ZLIB=FORCE_ON $(DISTCC_ARGS); \
	DESTDIR="$$stage" cmake --build '$(DEB_BUILD)' $(DEB_JOBS) --target install-distribution-stripped; \
	install -D -m 644 '$(ROOT)/LICENSE.TXT' "$$stage/usr/share/doc/$(NAME)/copyright"; \
	mkdir "$$stage/DEBIAN"; \
	chmod -R u+rwX,go+rX,go-w "$$stage"; \
	echo 'Source: $(NAME)' > '$(DEB_BUILD)/debian/control'; \
	depends=$$(cd '$(DEB_BUILD)' && find "$$stage$(DEB_PREFIX)/bin" -type f -exec dpkg-shlibdeps -O {} + | sed -n 's/^shlibs:Depends=//p'); \
	[ -n "$$depends" ] || { echo "make deb: dpkg-shlibdeps found no dependencies" >&2; exit 1; }; \
	{ echo 'Package: $(NAME)'; \
	  echo "Version: $(LLVM_VERSION)~$$stamp"; \
	  echo "Architecture: $$(dpkg --print-architecture)"; \
	  echo 'Maintainer: $(DEB_MAINTAINER)'; \
	  echo "Installed-Size: $$(du -sk --exclude=DEBIAN "$$stage" | cut -f1)"; \
	  echo "Depends: $$depends"; \
	  echo 'Section: devel'; \
	  echo 'Priority: optional'; \
	  echo 'Homepage: https://github.com/AutomotiveDevOps/llvm-project-tricore'; \
	  echo 'Description: LLVM toolchain from the llvm-tricore tree'; \
	  echo ' clang, lld and the LLVM binutils, in $(DEB_PREFIX).'; \
	  echo ' Code generation targets in this build: $(LLVM_TARGETS).'; \
	} > "$$stage/DEBIAN/control"; \
	dpkg-deb --root-owner-group -Zxz --build "$$stage" "$(DIST)/$$deb"

# Everything is linked statically, so the tools need no MSYS2 DLLs.
win:
	@[ "$(MSYSTEM)" = CLANG64 ] || { echo "make win: run this in an MSYS2 CLANG64 shell" >&2; exit 1; }
	@command -v makensis >/dev/null || { echo "make win: makensis was not found; install mingw-w64-clang-x86_64-nsis" >&2; exit 1; }
	set -eu; \
	exe=$$($(PACKAGE_NAME) '$(NAME)-windows-x64' exe); \
	stamp=$$($(PACKAGE_NAME)); \
	mkdir -p '$(DIST)' '$(WIN_BUILD)'; \
	stage=$$(mktemp -d '$(WIN_BUILD)/stage.XXXXXX'); \
	cmake -S '$(ROOT)/llvm' -B '$(WIN_BUILD)' $(CMAKE_ARGS) \
	  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
	  -DCMAKE_INSTALL_PREFIX="$$stage" \
	  -DLLVM_BUILD_STATIC=ON -DLLVM_ENABLE_ZLIB=OFF; \
	cmake --build '$(WIN_BUILD)' --target install-distribution-stripped; \
	cp '$(ROOT)/LICENSE.TXT' "$$stage/"; \
	makensis -V2 "-DSTAGE=$$(cygpath -w "$$stage")" \
	  "-DOUTFILE=$$(cygpath -w '$(DIST)')\\$$exe" \
	  "-DVERSION=$(LLVM_VERSION)~$$stamp" \
	  "$$(cygpath -w '$(ROOT)/packaging/tricore_toolchain.nsi')"; \
	echo "wrote $(DIST)/$$exe"

package-test:
	python3 '$(ROOT)/packaging/test_package_name.py'
