# SLDD is separate debug tooling. Only public business API objects are linked.
SLDD_API := $(call objects,sourceCode/tools/sldd/interface/ISlddMgr.cpp)
SLDD_CORE := $(call objects,sourceCode/tools/sldd/core/CommandRegistry.cpp)
SLDD_MODULES := $(call objects,sourceCode/services/ada/sldd/ADASlddModule.cpp sourceCode/services/power/sldd/PowerSlddModule.cpp)
SLDD_ROOT := $(call objects,sourceCode/tools/sldd/daemon/SlddDaemon.cpp)
$(BIN)/sldd-daemon: $(SUPPORT_OBJECTS) $(SLDD_API) $(SLDD_CORE) $(SLDD_MODULES) $(SLDD_ROOT) $(ADA_API) $(POWER_API) $(call objects,sourceCode/tools/sldd/daemon/main.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BIN)/tcu-cli: $(SUPPORT_OBJECTS) $(SLDD_API) $(SLDD_CORE) $(call objects,sourceCode/tools/sldd/client/main.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BUILD)/tests/sldd-registry: $(SUPPORT_OBJECTS) $(SLDD_API) $(SLDD_CORE) $(SLDD_MODULES) $(ADA_API) $(POWER_API) $(call objects,sourceCode/tools/sldd/tests/registry_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
.PHONY: build-sldd test-sldd-units test-sldd
build-sldd: $(BIN)/driver $(BIN)/sldd-daemon $(BIN)/tcu-cli
test-sldd-units: $(BUILD)/tests/sldd-registry
	$(BUILD)/tests/sldd-registry
test-sldd: build-sldd build-diagnostic $(BIN)/power-service test-sldd-units
	python3 tools/check_sldd.py --build-dir $(BIN)
