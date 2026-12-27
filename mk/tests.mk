DIAG_UNITS := diagnostic-state diagnostic-sync-fault kernel-transport simcan-flow-control ada-uds-validation
CORE_UNITS := power-state vehicle-data-state connectivity-state
UNITS := $(DIAG_UNITS) $(CORE_UNITS) sldd-registry
DIAG_STATE := $(call objects,$(call implementation,diagnostic)/src/DiagnosticState.cpp)
CAN_TRANSPORT := $(call objects,$(call implementation,mcu)/src/CanTransport.cpp)

$(UNIT_DIR)/diagnostic-state: $(call api,diagnostic) $(DIAG_STATE) \
    $(call objects,sourceCode/services/diagnostic/tests/diagnostic_state_test.cpp)
$(UNIT_DIR)/diagnostic-sync-fault: $(call api,diagnostic) $(DIAG_STATE) \
    $(call objects,sourceCode/services/diagnostic/tests/diagnostic_sync_fault_test.cpp)
$(UNIT_DIR)/diagnostic-sync-fault: private LINK_OPTIONS := -Wl,--wrap=fsync
$(UNIT_DIR)/kernel-transport: $(CAN_TRANSPORT) \
    $(call objects,$(call implementation,mcu)/src/KernelCanTransport.cpp sourceCode/services/mcu/tests/kernel_transport_test.cpp)
$(UNIT_DIR)/simcan-flow-control: $(CAN_TRANSPORT) \
    $(call objects,sourceCode/services/mcu/tests/simcan_flow_control_test.cpp)
$(UNIT_DIR)/ada-uds-validation: $(call objects,sourceCode/services/ada/tests/uds_validation_test.cpp)

$(UNIT_DIR)/power-state: $(call api,power) \
    $(call objects,$(call implementation,power)/src/PowerState.cpp sourceCode/services/power/tests/power_state_test.cpp)
$(UNIT_DIR)/vehicle-data-state: $(call api,vehicle-data) $(call api,power) \
    $(call objects,$(call implementation,vehicle-data)/src/VehicleDataState.cpp sourceCode/services/vehicle-data/tests/vehicle_data_state_test.cpp)
$(UNIT_DIR)/connectivity-state: $(call api,connectivity) \
    $(call objects,$(call implementation,connectivity)/src/ConnectivityState.cpp sourceCode/services/connectivity/tests/connectivity_state_test.cpp)
$(UNIT_DIR)/sldd-registry: $(SLDD_CORE) $(SLDD_MODULES) $(call objects,$(SLDD_DIR)/tests/registry_test.cpp)

$(addprefix $(UNIT_DIR)/,diagnostic-state diagnostic-sync-fault $(CORE_UNITS) sldd-registry): $(BINDER_OBJECTS)
$(addprefix $(UNIT_DIR)/,diagnostic-state diagnostic-sync-fault power-state connectivity-state): private LIBS := -lcrypto
$(addprefix $(UNIT_DIR)/,$(UNITS)): mk/tests.mk

.PHONY: test-units test-diagnostic-units test-core-units test-sldd-units
test-units: test-diagnostic-units test-core-units test-sldd-units
test-diagnostic-units: $(addprefix $(UNIT_DIR)/,$(DIAG_UNITS))
test-core-units: $(addprefix $(UNIT_DIR)/,$(CORE_UNITS))
test-sldd-units: $(UNIT_DIR)/sldd-registry
test-diagnostic-units test-core-units test-sldd-units:
	@set -e; for test in $^; do "$$test"; done

.PHONY: test-diagnostic test-core-services test-sldd check-config-declarations
test-diagnostic: build-diagnostic
	$(PYTHON) tools/check_diagnostic.py --build-dir "$(BIN)" --driver "$(BIN)/driver"
test-core-services: build-core-services
	$(PYTHON) tools/check_core_services.py --build-dir "$(BIN)"
test-sldd: build-sldd build-diagnostic power-service test-sldd-units
	$(PYTHON) tools/check_sldd.py --build-dir "$(BIN)"

CONFIG := sourceCode/services/configuration
CONFIG_INCLUDES := -I$(CONFIG)/interface -I$(CONFIG)/service/include -I.
check-config-declarations:
	@set -e; for header in $(CONFIG)/interface/*.hpp $(CONFIG)/service/include/*.hpp; do \
	    printf '#include "%s"\n' "$$header" | $(COMPILE) $(CONFIG_INCLUDES) -x c++ -fsyntax-only -; \
	done
	$(COMPILE) $(CONFIG_INCLUDES) -fsyntax-only $(CONFIG)/service/src/declaration_check.cpp
