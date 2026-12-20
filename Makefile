CXX ?= c++
BUILD ?= $(abspath build/diagnostic)
BIN := $(BUILD)/bin
BINDER_ROOT := sourceCode/binderSocket
BINDER_SOURCE := $(BUILD)/binder-source
BINDER_BUILD := $(BUILD)/binder
ASIO_INCLUDE ?= $(if $(wildcard build/deps/asio/include/asio.hpp),$(abspath build/deps/asio/include),/usr/include)
NATIVE_LAYERS := logging protocol transport rpc runtime application
NATIVE_INCLUDES := $(foreach layer,$(NATIVE_LAYERS),-I$(BINDER_SOURCE)/framework/$(layer)/include)
CPPFLAGS := -DASIO_STANDALONE -IsourceCode -I$(ASIO_INCLUDE) $(NATIVE_INCLUDES)
CXXFLAGS ?= -std=c++17 -O0 -g -Wall -Wextra -Wpedantic -Werror
LDFLAGS ?=
LDLIBS := -pthread
# Snapshot checksums and operation fingerprints are local to these services.
$(addprefix $(BIN)/,mcu-service diagnostic-service power-service connectivity-service) \
$(addprefix $(BUILD)/tests/,diagnostic-state diagnostic-sync-fault power-state connectivity-state): private LDLIBS += -lcrypto
objects = $(addprefix $(BUILD)/obj/,$(patsubst %.cpp,%.o,$(1)))
MCU_API := $(call objects,$(wildcard sourceCode/services/mcu/interface/*.cpp))
DIAG_API := $(call objects,$(wildcard sourceCode/services/diagnostic/interface/*.cpp))
REMOTE_API := $(call objects,$(wildcard sourceCode/services/remotediag/interface/*.cpp))
ADA_API := $(call objects,$(wildcard sourceCode/services/ada/interface/*.cpp))
NATIVE_OBJECTS = $(wildcard $(BINDER_BUILD)/obj/framework/*/src/*.o)
.DEFAULT_GOAL := build-diagnostic

.PHONY: prepare-binder binder-runtime build-diagnostic test-diagnostic check-config-declarations
prepare-binder:
	python3 tools/prepare_binder.py --source $(BINDER_ROOT) --output $(BINDER_SOURCE)

binder-runtime: prepare-binder
	$(MAKE) -C $(BINDER_SOURCE) libs driver BUILD_DIR="$(BINDER_BUILD)" ASIO_INCLUDE="$(abspath $(ASIO_INCLUDE))" CXX="$(CXX)"

$(BUILD)/obj/sourceCode/services/mcu/%: CPPFLAGS += -IsourceCode/services/mcu/interface -IsourceCode/services/mcu/service/include
$(BUILD)/obj/sourceCode/services/diagnostic/%: CPPFLAGS += -IsourceCode/services/diagnostic/interface -IsourceCode/services/diagnostic/service/include
$(BUILD)/obj/sourceCode/services/remotediag/%: CPPFLAGS += -IsourceCode/services/remotediag/interface -IsourceCode/services/remotediag/service/include -IsourceCode/services/mcu/interface -IsourceCode/services/diagnostic/interface
$(BUILD)/obj/sourceCode/services/ada/%: CPPFLAGS += -IsourceCode/services/ada/interface -IsourceCode/services/ada/service/include -IsourceCode/services/remotediag/interface -IsourceCode/services/mcu/interface -IsourceCode/services/diagnostic/interface

$(BUILD)/obj/sourceCode/tools/%: CPPFLAGS += -IsourceCode/services/ada/interface

$(BUILD)/obj/%.o: %.cpp Makefile | prepare-binder
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(BIN)/driver: binder-runtime
	@mkdir -p $(dir $@)
	ln -sfn ../binder/driver $@

$(BIN)/mcu-service: $(MCU_API) $(call objects,$(wildcard sourceCode/services/mcu/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(BIN)/diagnostic-service: $(DIAG_API) $(call objects,$(wildcard sourceCode/services/diagnostic/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(BIN)/remotediag-service: $(REMOTE_API) $(MCU_API) $(DIAG_API) $(call objects,$(wildcard sourceCode/services/remotediag/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(BIN)/ada-service: $(ADA_API) $(REMOTE_API) $(MCU_API) $(call objects,$(wildcard sourceCode/services/ada/service/src/*.cpp)) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(BIN)/diagnostic-cli: $(ADA_API) $(call objects,sourceCode/tools/diagnostic_cli.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

build-diagnostic: $(addprefix $(BIN)/,driver mcu-service diagnostic-service remotediag-service ada-service diagnostic-cli)

test-diagnostic: build-diagnostic
	python3 tools/check_diagnostic.py --build-dir $(BIN) --driver $(BIN)/driver

UNIT_DIR := $(BUILD)/tests
DIAG_STATE := $(call objects,sourceCode/services/diagnostic/service/src/DiagnosticState.cpp)
CAN_TRANSPORT := $(call objects,sourceCode/services/mcu/service/src/CanTransport.cpp sourceCode/services/mcu/service/src/KernelCanTransport.cpp)
$(UNIT_DIR)/diagnostic-state: $(DIAG_API) $(DIAG_STATE) $(call objects,sourceCode/services/diagnostic/tests/diagnostic_state_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@

$(UNIT_DIR)/diagnostic-sync-fault: $(DIAG_API) $(DIAG_STATE) $(call objects,sourceCode/services/diagnostic/tests/diagnostic_sync_fault_test.cpp) | binder-runtime
	@mkdir -p $(dir $@)
	$(CXX) $^ $(NATIVE_OBJECTS) $(LDFLAGS) -Wl,--wrap=fsync $(LDLIBS) -o $@

$(UNIT_DIR)/kernel-transport: $(CAN_TRANSPORT) $(call objects,sourceCode/services/mcu/tests/kernel_transport_test.cpp)
	@mkdir -p $(dir $@)
	$(CXX) $^ $(LDFLAGS) -pthread -o $@

$(UNIT_DIR)/simcan-flow-control: $(call objects,sourceCode/services/mcu/service/src/CanTransport.cpp sourceCode/services/mcu/tests/simcan_flow_control_test.cpp)
	@mkdir -p $(dir $@)
	$(CXX) $^ $(LDFLAGS) -pthread -o $@

$(UNIT_DIR)/ada-uds-validation: $(call objects,sourceCode/services/ada/tests/uds_validation_test.cpp)
	@mkdir -p $(dir $@)
	$(CXX) $^ $(LDFLAGS) -pthread -o $@

.PHONY: test-diagnostic-units
test-diagnostic-units: $(addprefix $(UNIT_DIR)/,diagnostic-state diagnostic-sync-fault kernel-transport simcan-flow-control ada-uds-validation)
	$(UNIT_DIR)/diagnostic-state
	$(UNIT_DIR)/diagnostic-sync-fault
	$(UNIT_DIR)/kernel-transport
	$(UNIT_DIR)/simcan-flow-control
	$(UNIT_DIR)/ada-uds-validation

check-config-declarations:
	@set -e; for header in sourceCode/services/configuration/interface/*.hpp sourceCode/services/configuration/service/include/*.hpp; do \
	 printf '#include "%s"\n' "$$header" | $(CXX) -std=c++17 -Wall -Wextra -Wpedantic -Werror -IsourceCode/services/configuration/interface -IsourceCode/services/configuration/service/include -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) -std=c++17 -Wall -Wextra -Wpedantic -Werror -IsourceCode/services/configuration/interface -IsourceCode/services/configuration/service/include -fsyntax-only sourceCode/services/configuration/service/src/declaration_check.cpp

-include $(shell find $(BUILD)/obj -name '*.d' 2>/dev/null)
include tools/quality.mk
include tools/core-services.mk

include tools/sldd.mk
