# Versioned diagnostic integration. Native dependency remains pinned and clean;
# its optional concurrency/timeout adaptation is generated under ignored build/.
V1_BUILD ?= $(abspath build/v1)
V1_BINDER_SOURCE := $(V1_BUILD)/binder-source
V1_BINDER_BUILD := $(V1_BUILD)/binder
V1_CPPFLAGS := -DASIO_STANDALONE -I$(ASIO_INCLUDE) -IsourceCode/common \
    -IsourceCode/third_party/nlohmann/include \
    $(foreach layer,logging protocol transport rpc runtime application,-I$(V1_BINDER_SOURCE)/framework/$(layer)/include)
V1_CXXFLAGS := -std=c++17 -O0 -g -Wall -Wextra -Wpedantic -Werror
V1_COMMON := $(V1_BUILD)/obj/sourceCode/common/v1/Rpc.o
V1_MCU_SOURCES = $(wildcard sourceCode/services/mcu/service/src/*.cpp)
V1_REMOTE_SOURCES = $(wildcard sourceCode/services/remotediag/service/src/*V1*.cpp)
V1_ADA_SOURCES = $(wildcard sourceCode/services/ada/service/src/*V1*.cpp)
v1objects = $(addprefix $(V1_BUILD)/obj/,$(patsubst %.cpp,%.o,$(1)))

.PHONY: prepare-diagnostic-v1 binder-diagnostic-v1 v1-common build-diagnostic-v1 test-diagnostic-v1 test-v1-rpc
prepare-diagnostic-v1:
	python3 tools/prepare_v1_binder.py --source $(BINDER_ROOT) --output $(V1_BINDER_SOURCE)

binder-diagnostic-v1: prepare-diagnostic-v1
	$(MAKE) -C $(V1_BINDER_SOURCE) libs driver BUILD_DIR="$(V1_BINDER_BUILD)" ASIO_INCLUDE="$(abspath $(ASIO_INCLUDE))" CXX="$(CXX)"

$(V1_BUILD)/obj/sourceCode/services/mcu/%: V1_CPPFLAGS += -IsourceCode/services/mcu/interface -IsourceCode/services/mcu/service/include
$(V1_BUILD)/obj/sourceCode/services/remotediag/%: V1_CPPFLAGS += -IsourceCode/services/remotediag/interface -IsourceCode/services/remotediag/service/include -DTCU_REMOTEDIAG_V1_MAIN
$(V1_BUILD)/obj/sourceCode/services/ada/%: V1_CPPFLAGS += -IsourceCode/services/ada/interface -IsourceCode/services/ada/service/include -DTCU_ADA_V1_MAIN
$(V1_BUILD)/obj/sourceCode/services/mcu/service/src/MCUMgr.o: V1_CPPFLAGS += -DTCU_MCU_SERVICE_MAIN

$(V1_BUILD)/obj/%.o: %.cpp sourceCode/common/v1/Rpc.hpp sourceCode/common/v1/build.mk | prepare-diagnostic-v1
	@mkdir -p $(dir $@)
	$(CXX) $(V1_CPPFLAGS) $(V1_CXXFLAGS) -MMD -MP -c $< -o $@

v1-common: binder-diagnostic-v1 $(V1_COMMON) $(V1_BUILD)/obj/sourceCode/common/v1/Client.o
	$(CXX) $(V1_COMMON) $(V1_BUILD)/obj/sourceCode/common/v1/Client.o $(V1_BINDER_BUILD)/obj/framework/*/src/*.o -pthread -lcrypto -o $(V1_BUILD)/v1-client

build-diagnostic-v1: v1-common $(call v1objects,$(V1_MCU_SOURCES) $(V1_REMOTE_SOURCES) $(V1_ADA_SOURCES))
	$(CXX) $(V1_COMMON) $(call v1objects,$(V1_MCU_SOURCES)) $(V1_BINDER_BUILD)/obj/framework/*/src/*.o -pthread -lcrypto -o $(V1_BUILD)/mcu-service
	$(CXX) $(V1_COMMON) $(call v1objects,$(V1_REMOTE_SOURCES)) $(V1_BINDER_BUILD)/obj/framework/*/src/*.o -pthread -lcrypto -o $(V1_BUILD)/remotediag-service
	$(CXX) $(V1_COMMON) $(call v1objects,$(V1_ADA_SOURCES)) $(V1_BINDER_BUILD)/obj/framework/*/src/*.o -pthread -lcrypto -o $(V1_BUILD)/ada-service

test-diagnostic-v1: build-diagnostic-v1
	python3 tools/check_diagnostic_v1.py --build-dir $(V1_BUILD) --driver $(V1_BINDER_BUILD)/driver --simulator sourceCode/simulators/ecu_simulator.py

-include $(shell find $(V1_BUILD)/obj -name '*.d' 2>/dev/null)

$(V1_BUILD)/rpc-probe: binder-diagnostic-v1 $(V1_COMMON) $(V1_BUILD)/obj/sourceCode/common/v1/tests/RpcProbe.o
	$(CXX) $(V1_COMMON) $(V1_BUILD)/obj/sourceCode/common/v1/tests/RpcProbe.o $(V1_BINDER_BUILD)/obj/framework/*/src/*.o -pthread -lcrypto -o $@

test-v1-rpc: v1-common $(V1_BUILD)/rpc-probe
	python3 tools/check_v1_rpc.py --build-dir $(V1_BUILD)
