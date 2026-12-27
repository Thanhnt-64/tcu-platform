# Keep the pinned dependency and its downstream build copy separate.
BINDER_ROOT := sourceCode/binderSocket
BINDER_SOURCE := $(OUT)/binder-source
BINDER_READY := $(BINDER_SOURCE)/.binding-adaptation
BINDER_LAYERS := logging protocol transport rpc runtime application
BINDER_FLAGS := -DASIO_STANDALONE $(ASIO_FLAGS) \
    $(foreach layer,$(BINDER_LAYERS),-I$(BINDER_SOURCE)/framework/$(layer)/include)

# Enumerate sources, never stale .o files left by another revision.
binder_objects = $(patsubst $(BINDER_ROOT)/%.cpp,$(OBJ)/binder/%.o,\
    $(foreach layer,$(1),$(wildcard $(BINDER_ROOT)/framework/$(layer)/src/*.cpp)))
BINDER_OBJECTS := $(call binder_objects,$(BINDER_LAYERS))
DRIVER_OBJECTS := $(OBJ)/binder/driver/src/main.o $(OBJ)/binder/driver/src/Driver.o \
    $(call binder_objects,logging protocol transport rpc)

.PHONY: prepare-binder binder-runtime
prepare-binder: $(BINDER_READY)
binder-runtime: $(BINDER_OBJECTS) $(BIN)/driver

# Fail before launching parallel compilations if Asio is missing.
.PHONY: check-asio
check-asio:
ifneq ($(strip $(ASIO_INCLUDE)),)
	@test -f "$(ASIO_INCLUDE)/asio.hpp" || { echo "Missing $(ASIO_INCLUDE)/asio.hpp. Check ASIO_INCLUDE." >&2; exit 2; }
else
	@$(COMPILE) -DASIO_STANDALONE -include asio.hpp -E -x c++ /dev/null -o /dev/null || \
	    { echo "Check the toolchain or set ASIO_INCLUDE to the directory containing asio.hpp." >&2; exit 2; }
endif

$(BINDER_READY): FORCE
	@$(PYTHON) tools/prepare_binder.py --source "$(BINDER_ROOT)" --output "$(BINDER_SOURCE)"

$(OBJ)/binder/%.o: $(BINDER_ROOT)/%.cpp $(BINDER_READY) $(BUILD_OPTIONS) mk/binder.mk mk/config.mk | check-asio
	@mkdir -p "$(@D)"
	$(COMPILE) $(BINDER_FLAGS) -I$(BINDER_SOURCE)/driver/include -MMD -MP -c "$(BINDER_SOURCE)/$*.cpp" -o "$@"

$(BIN)/driver: $(DRIVER_OBJECTS)
