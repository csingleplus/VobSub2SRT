CMAKE ?= cmake
.PHONY: all clean configure distclean install uninstall package deb-pkg dput docs build

all: configure build

clean:
	$(MAKE) -C build clean

configure:
	@mkdir -p build
	cd build && $(CMAKE) ..

distclean:
	rm -rf build/

docs:
	$(MAKE) -C build docs

install:
	$(MAKE) -C build install

uninstall:
	$(MAKE) -C build uninstall

package: configure build
	$(MAKE) -C build package

deb-pkg:
	@dpkg-buildpackage -us -uc

dput:
	@if [ -d build/Debian ]; then \
		git dch --snapshot --since=465fa781b93e66cfb7080c55880969cb4631d584; \
		$(MAKE) -C build dput; \
	else \
		echo 'Use ./configure -DENABLE_PPA=True to activate PPA support.'; \
	fi

build:
	$(MAKE) -C build
