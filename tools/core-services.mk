# Current core-service targets reuse the same native binder/support object graph.
POWER_API := $(call objects,$(wildcard sourceCode/services/power/interface/*.cpp))
VEHICLE_API := $(call objects,$(wildcard sourceCode/services/vehicle-data/interface/*.cpp))
CONNECTIVITY_API := $(call objects,$(wildcard sourceCode/services/connectivity/interface/*.cpp))
$(BUILD)/obj/sourceCode/services/power/%: CPPFLAGS += -IsourceCode/services/power/interface -IsourceCode/services/power/service/include
$(BUILD)/obj/sourceCode/services/vehicle-data/%: CPPFLAGS += -IsourceCode/services/vehicle-data/interface -IsourceCode/services/vehicle-data/service/include
$(BUILD)/obj/sourceCode/services/connectivity/%: CPPFLAGS += -IsourceCode/services/connectivity/interface -IsourceCode/services/connectivity/service/include

$(BIN)/power-service: $(SUPPORT_OBJECTS) $(POWER_API) $(call objects,$(wildcard sourceCode/services/power/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BIN)/vehicle-data-service: $(SUPPORT_OBJECTS) $(VEHICLE_API) $(POWER_API) $(call objects,$(wildcard sourceCode/services/vehicle-data/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BIN)/connectivity-service: $(SUPPORT_OBJECTS) $(CONNECTIVITY_API) $(call objects,$(wildcard sourceCode/services/connectivity/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
.PHONY: build-core-services build-platform
build-core-services: $(addprefix $(BIN)/,driver power-service vehicle-data-service connectivity-service)
build-platform: build-diagnostic build-core-services

$(BUILD)/tests/power-state: $(SUPPORT_OBJECTS) $(POWER_API) $(call objects,sourceCode/services/power/service/src/PowerState.cpp sourceCode/services/power/tests/power_state_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BUILD)/tests/vehicle-data-state: $(SUPPORT_OBJECTS) $(VEHICLE_API) $(POWER_API) $(call objects,sourceCode/services/vehicle-data/service/src/VehicleDataState.cpp sourceCode/services/vehicle-data/tests/vehicle_data_state_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
$(BUILD)/tests/connectivity-state: $(SUPPORT_OBJECTS) $(CONNECTIVITY_API) $(call objects,sourceCode/services/connectivity/service/src/ConnectivityState.cpp sourceCode/services/connectivity/tests/connectivity_state_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
.PHONY: test-core-units
test-core-units: $(addprefix $(BUILD)/tests/,power-state vehicle-data-state connectivity-state)
	$(BUILD)/tests/power-state
	$(BUILD)/tests/vehicle-data-state
	$(BUILD)/tests/connectivity-state

$(BIN)/core-services-cli: $(SUPPORT_OBJECTS) $(POWER_API) $(VEHICLE_API) $(CONNECTIVITY_API) $(call objects,sourceCode/tools/core_services_cli.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
build-core-services: $(BIN)/core-services-cli

.PHONY: test-core-services
test-core-services: build-core-services
	python3 tools/check_core_services.py --build-dir $(BIN)
