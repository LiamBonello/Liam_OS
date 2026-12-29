.PHONY: all core core-debug run run-debug check check-tools check-x86_64 check-storage-safety-host check-memory-safety-host check-installer-safety-host check-gpt-safety-host check-update-safety-host check-display-safety-host check-keyboard-safety-host x86_64-update-candidate check-x86_64-update-candidate check-x86_64-usb check-x86_64-disk-safety check-x86_64-uefi check-x86_64-installed-disk check-x86_64-installer production-check hardware-profile x86_64-info x86_64-check-tools x86_64-iso-check-tools x86_64-kernel x86_64-iso x86_64-usb-image x86_64-installed-image x86_64-release x86_64-run desktop-check desktop-build desktop-vm-check clean manifest dist structure

all: x86_64-iso

core: x86_64-iso

core-debug:
	$(MAKE) -C core x86_64-kernel

run: x86_64-run

run-debug: x86_64-run

check: check-storage-safety-host check-memory-safety-host check-installer-safety-host check-gpt-safety-host check-update-safety-host check-display-safety-host check-keyboard-safety-host check-x86_64

check-storage-safety-host:
	./scripts/check-storage-safety-host.sh

check-memory-safety-host:
	./scripts/check-memory-safety-host.sh

check-installer-safety-host:
	./scripts/check-installer-safety-host.sh

check-gpt-safety-host:
	./scripts/check-gpt-safety-host.sh

check-display-safety-host:
	./scripts/check-display-safety-host.sh

check-keyboard-safety-host:
	./scripts/check-keyboard-safety-host.sh

check-update-safety-host:
	PYTHONDONTWRITEBYTECODE=1 python3 tests/update_lab.py

x86_64-update-candidate:
	./scripts/build-x86_64-update-candidate.sh

check-x86_64-update-candidate:
	./scripts/check-x86_64-update-candidate.sh

check-x86_64-usb:
	./scripts/check-x86_64-usb.sh

check-x86_64-disk-safety:
	./scripts/check-x86_64-disk-safety.sh

check-tools: x86_64-iso-check-tools

check-x86_64:
	./scripts/check-x86_64.sh

check-x86_64-uefi:
	./scripts/check-x86_64-uefi.sh

check-x86_64-installed-disk:
	./scripts/check-x86_64-installed-disk.sh

check-x86_64-installer:
	./scripts/check-x86_64-installer.sh

production-check:
	./scripts/check-production-readiness.sh

hardware-profile:
	sh ./scripts/print-x86_64-hardware-profile.sh

x86_64-info:
	@echo "Liam_OS x86_64 is the active development target."
	@echo "Top-level defaults: make, make run, make check, and make check-tools target x86_64."
	@echo "Native is now x86_64-only; make desktop-check, make desktop-build and make desktop-vm-check target the separate Desktop edition."

x86_64-check-tools:
	$(MAKE) -C core x86_64-check-tools

x86_64-iso-check-tools:
	$(MAKE) -C core x86_64-iso-check-tools

x86_64-kernel:
	$(MAKE) -C core x86_64-kernel

x86_64-iso:
	$(MAKE) -C core x86_64-iso

x86_64-usb-image:
	mkdir -p dist
	./scripts/install-x86_64-to-disk-image.sh --yes dist/liam_os_x86_64_usb.img

x86_64-installed-image:
	./scripts/build-x86_64-installed-image.sh

x86_64-release:
	./scripts/build-x86_64-release.sh

x86_64-run:
	$(MAKE) -C core x86_64-run

desktop-check:
	PYTHONDONTWRITEBYTECODE=1 python3 desktop/check-source.py
	PYTHONDONTWRITEBYTECODE=1 python3 desktop/test-harness.py

# Use only in a disposable Debian 13 build VM/container.
desktop-build: desktop-check
	./desktop/build.sh "$(abspath dist/desktop)"

desktop-vm-check:
	python3 desktop/check-vm.py dist/desktop/liam-os-desktop-amd64.iso --report-dir dist/desktop

clean:
	$(MAKE) -C core clean
	rm -rf dist

manifest:
	find . \
		-path './.git' -prune -o \
		-path './core/build' -prune -o \
		-path './dist' -prune -o \
		-type f -print | sort > SOURCE_MANIFEST.txt

dist: manifest
	./scripts/package-source.sh

structure:
	find . -path './.git' -prune -o -path './core/build' -prune -o -type f -print | sort
