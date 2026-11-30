BUILD_DIR := build
BUILD32_DIR := build32

DISTRO_ID := $(shell if [ -e /etc/os-release ] ; then source /etc/os-release; echo $$ID; fi)

VKCUBE_COMMAND := vkcube --wsi xlib

ifeq ($(DISTRO_ID),debian)
	LIB32_DIR := lib/i386-linux-gnu
else
	LIB32_DIR := lib32
endif

.PHONY: build
build: config
	ninja -C $(BUILD_DIR)

.PHONY: build-lib32
build-lib32: config-lib32
	ninja -C $(BUILD32_DIR)

.PHONY: config
config:
	meson setup --prefix "$(HOME)/.local" --buildtype=release $(BUILD_DIR)

.PHONY: config-lib32
config-lib32:
	ASFLAGS=--32 CFLAGS=-m32 CXXFLAGS=-m32 PKG_CONFIG_PATH=/usr/$(LIB32_DIR)/pkgconfig \
		meson setup --prefix "$(HOME)/.local" --buildtype=release --libdir=$(LIB32_DIR) \
		--force-fallback-for=inih,spdlog $(BUILD32_DIR)

.PHONY: debug
debug:
	meson setup --prefix "$(HOME)/.local" --buildtype=debug $(BUILD_DIR)
	ninja -C $(BUILD_DIR)
	meson install -C "$(BUILD_DIR)" --skip-subprojects
	ENABLE_VKSHADE=1 gdb -ex=run --args $(VKCUBE_COMMAND)

.PHONY: install
install: build
	meson install -C "$(BUILD_DIR)" --skip-subprojects

.PHONY: install-lib32
install-lib32: build-lib32
	meson install -C "$(BUILD32_DIR)" --skip-subprojects

.PHONY: tests
tests: config
	meson configure build -Dtests=true
	meson test -C build --suite vkShade
	meson configure build -Dtests=false

.PHONY: uninstall
uninstall:
	ninja uninstall -C "$(BUILD_DIR)"

.PHONY: uninstall-lib32
uninstall-lib32:
	ninja uninstall -C "$(BUILD32_DIR)"

.PHONY: test
test: install
	ENABLE_VKSHADE=1 VKSHADE_LOG_LEVEL=trace $(VKCUBE_COMMAND)

.PHONY: validate
validate: install
	VK_LOADER_LAYERS_ENABLE=VK_LAYER_KHRONOS_validation \
	VK_VALIDATION_VALIDATE_SYNC=1 \
	ENABLE_VKSHADE=1 $(VKCUBE_COMMAND)

.PHONY: docs
docs: venv
	doxygen docs/Doxyfile
	source venv/bin/activate && mkdocs serve --config-file docs/mkdocs.yml

venv:
	python -m venv venv
	source venv/bin/activate && pip install mkdocs mkdocs-material

.PHONY: clean
clean:
	rm -rf $(BUILD_DIR)
	rm -rf $(BUILD32_DIR)
	meson subprojects purge --confirm
	rm -rf docs/content/reference/generated/csharp venv
