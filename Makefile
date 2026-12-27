.DEFAULT_GOAL := build-diagnostic
.DELETE_ON_ERROR:

include mk/config.mk
include mk/binder.mk
include mk/services.mk
include mk/tools.mk
include mk/tests.mk
include mk/install.mk
include tools/quality.mk

PROGRAMS := $(RUNTIME) $(TOOLS)
.PHONY: all build-runtime build-tools build-platform build-diagnostic build-core-services build-sldd $(PROGRAMS)
all: build-platform build-sldd
build-runtime: $(RUNTIME)
build-tools: $(TOOLS)
build-platform: build-runtime $(CLI)
build-diagnostic: driver mcu-service diagnostic-service remotediag-service ada-service diagnostic-cli
build-core-services: driver power-service vehicle-data-service connectivity-service core-services-cli
build-sldd: driver $(SLDD)
$(PROGRAMS): %: $(BIN)/%

$(addprefix $(BIN)/,$(filter-out driver,$(PROGRAMS))): $(BINDER_OBJECTS)
$(OBJ)/sourceCode/%.o: sourceCode/%.cpp $(BINDER_READY) $(BUILD_OPTIONS) Makefile mk/config.mk mk/services.mk mk/tools.mk mk/binder.mk | check-asio
	@mkdir -p "$(@D)"
	$(COMPILE) -IsourceCode $(INCLUDES) $(BINDER_FLAGS) -MMD -MP -c "$<" -o "$@"

# Link to a temporary file to replace legacy driver symlinks safely.
$(addprefix $(BIN)/,$(PROGRAMS)) $(addprefix $(UNIT_DIR)/,$(UNITS)): Makefile mk/config.mk mk/services.mk mk/tools.mk mk/binder.mk
	@mkdir -p "$(@D)"
	$(LINK) $(LINK_OPTIONS) $(filter %.o,$^) $(LIBS) $(LDLIBS) -pthread -o "$@.tmp"
	mv -f "$@.tmp" "$@"

.PHONY: clean
clean:
	@if test -f "$(BUILD_OPTIONS)"; then \
	    rm -rf -- "$(OBJ)" "$(BINDER_SOURCE)" && \
	    rm -f -- $(addprefix $(BIN)/,$(PROGRAMS)) $(addprefix $(UNIT_DIR)/,$(UNITS)) "$(BUILD_OPTIONS)"; \
	fi

.PHONY: help
help:
	@echo "make [-j2] [BUILD=dir] <target>"
	@echo "Groups: all build-runtime build-platform build-diagnostic build-core-services build-sldd build-tools"
	@echo "Programs: $(PROGRAMS)"
	@echo "Tests: test-units test-diagnostic test-core-services test-sldd check-install review-check"
	@echo "Staging: make install DESTDIR=dir [PREFIX=/usr]   (runtime)"
	@echo "         make install-tools DESTDIR=dir          (CLI and SLDD)"
	@echo "         make install-all or install-<program> DESTDIR=dir"
	@echo "Clean: make clean [BUILD=dir]   (keeps staging)"

-include $(shell find "$(OBJ)" -name '*.d' 2>/dev/null)
