CXX ?= c++
CONFIG_ROOT := sourceCode/services/configuration
CONFIG_CPPFLAGS := -I$(CONFIG_ROOT)/interface -I$(CONFIG_ROOT)/service/include
CONFIG_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror
CONFIG_HEADERS := $(wildcard $(CONFIG_ROOT)/interface/*.hpp) \
                  $(wildcard $(CONFIG_ROOT)/service/include/*.hpp)
REMOTEDIAG_ROOT := sourceCode/services/remotediag
BINDER_ROOT := sourceCode/binderSocket
ASIO_INCLUDE ?= $(if $(wildcard $(BINDER_ROOT)/.deps/asio/usr/include/asio.hpp),$(BINDER_ROOT)/.deps/asio/usr/include,/usr/include)
REMOTEDIAG_BUILD ?= $(abspath build/remotediag)
BINDER_BUILD ?= $(REMOTEDIAG_BUILD)/binderSocket
BINDER_INCLUDES := $(foreach layer,logging protocol transport rpc runtime application,-I$(BINDER_ROOT)/framework/$(layer)/include)
REMOTEDIAG_CPPFLAGS := -DASIO_STANDALONE -I$(ASIO_INCLUDE) $(BINDER_INCLUDES) \
                      -I$(REMOTEDIAG_ROOT)/interface -I$(REMOTEDIAG_ROOT)/service/include
REMOTEDIAG_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror
REMOTEDIAG_HEADERS := $(wildcard $(REMOTEDIAG_ROOT)/interface/*.h) \
                      $(wildcard $(REMOTEDIAG_ROOT)/service/include/*.h)
REMOTEDIAG_SOURCES := $(wildcard $(REMOTEDIAG_ROOT)/interface/*.cpp) \
                      $(wildcard $(REMOTEDIAG_ROOT)/service/src/*.cpp)

.PHONY: check-config-declarations check-remotediag-declarations binder-runtime build-remotediag test-remotediag
.DEFAULT_GOAL := check-config-declarations

# Syntax-only: no executable, business method bodies or third-party integration.
check-config-declarations:
	@set -e; for config_header in $(CONFIG_HEADERS); do \
	    printf '#include "%s"\n' "$$config_header" | \
	    $(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -fsyntax-only $(CONFIG_ROOT)/service/src/declaration_check.cpp

check-remotediag-declarations:
	@set -e; for remotediag_header in $(REMOTEDIAG_HEADERS); do \
	    printf '#include "%s"\n' "$$remotediag_header" | \
	    $(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -fsyntax-only $(REMOTEDIAG_SOURCES)
	@printf '#include "IRemoteDiagMgr.h"\n#include "RemoteDiagMgr.h"\n#include "RemoteDiagInputMgr.h"\n' | \
	    $(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -x c++ -fsyntax-only -

# Draft packaging: upstream exports objects rather than a library target.
# Reuse its own build rules, keep all generated output outside the submodule.
binder-runtime:
	$(MAKE) -C $(BINDER_ROOT) libs driver BUILD_DIR="$(abspath $(BINDER_BUILD))" ASIO_INCLUDE="$(abspath $(ASIO_INCLUDE))" CXX="$(CXX)"

$(REMOTEDIAG_BUILD)/interface.o: $(REMOTEDIAG_ROOT)/interface/IRemoteDiagMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -MMD -MP -c $< -o $@

$(REMOTEDIAG_BUILD)/input.o: $(REMOTEDIAG_ROOT)/service/src/RemoteDiagInputMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -MMD -MP -c $< -o $@

$(REMOTEDIAG_BUILD)/service.o: $(REMOTEDIAG_ROOT)/service/src/RemoteDiagMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -DTCU_REMOTEDIAG_SERVICE_MAIN -MMD -MP -c $< -o $@

$(REMOTEDIAG_BUILD)/client.cpp: tools/check_remotediag_ipc.py
	@mkdir -p $(dir $@)
	python3 $< --write-client $@

$(REMOTEDIAG_BUILD)/client.o: $(REMOTEDIAG_BUILD)/client.cpp Makefile
	$(CXX) $(REMOTEDIAG_CPPFLAGS) $(REMOTEDIAG_CXXFLAGS) -MMD -MP -c $< -o $@

build-remotediag: binder-runtime $(addprefix $(REMOTEDIAG_BUILD)/,interface.o input.o service.o client.o)
	$(CXX) $(REMOTEDIAG_BUILD)/interface.o $(REMOTEDIAG_BUILD)/input.o $(REMOTEDIAG_BUILD)/service.o $(BINDER_BUILD)/obj/framework/*/src/*.o -pthread -o $(REMOTEDIAG_BUILD)/remotediag-service
	$(CXX) $(REMOTEDIAG_BUILD)/interface.o $(REMOTEDIAG_BUILD)/client.o $(BINDER_BUILD)/obj/framework/*/src/*.o -pthread -o $(REMOTEDIAG_BUILD)/remotediag-client

test-remotediag: build-remotediag
	python3 tools/check_remotediag_ipc.py --build-dir "$(REMOTEDIAG_BUILD)" --driver "$(BINDER_BUILD)/driver"

-include $(wildcard $(REMOTEDIAG_BUILD)/*.d)
