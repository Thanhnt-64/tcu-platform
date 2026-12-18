CXX ?= c++
CONFIG_ROOT := sourceCode/services/configuration
CONFIG_CPPFLAGS := -I$(CONFIG_ROOT)/interface -I$(CONFIG_ROOT)/service/include
CONFIG_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror
CONFIG_HEADERS := $(wildcard $(CONFIG_ROOT)/interface/*.hpp) \
                  $(wildcard $(CONFIG_ROOT)/service/include/*.hpp)
REMOTEDIAG_ROOT := sourceCode/services/remotediag
BINDER_ROOT := sourceCode/binderSocket
ASIO_INCLUDE ?= $(if $(wildcard build/deps/asio/include/asio.hpp),$(abspath build/deps/asio/include),$(if $(wildcard $(BINDER_ROOT)/.deps/asio/usr/include/asio.hpp),$(BINDER_ROOT)/.deps/asio/usr/include,/usr/include))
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
ADA_ROOT := sourceCode/services/ada
ADA_BUILD ?= $(abspath build/ada)
ADA_CPPFLAGS := -DASIO_STANDALONE -I$(ASIO_INCLUDE) $(BINDER_INCLUDES) \
                -I$(ADA_ROOT)/interface -I$(ADA_ROOT)/service/include -I$(REMOTEDIAG_ROOT)/interface
ADA_CXXFLAGS := $(REMOTEDIAG_CXXFLAGS)
ADA_HEADERS := $(wildcard $(ADA_ROOT)/interface/*.h) $(wildcard $(ADA_ROOT)/service/include/*.h)
ADA_SOURCES := $(wildcard $(ADA_ROOT)/interface/*.cpp) $(wildcard $(ADA_ROOT)/service/src/*.cpp)

.PHONY: check-config-declarations check-remotediag-declarations check-ada-declarations binder-runtime build-remotediag test-remotediag build-ada test-ada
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

check-ada-declarations:
	@set -e; for ada_header in $(ADA_HEADERS); do \
	    printf '#include "%s"\n' "$$ada_header" | \
	    $(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -fsyntax-only $(ADA_SOURCES)
	@printf '#include "IADAMgr.h"\n#include "ADAMgr.h"\n#include "ADAInputMgr.h"\n' | \
	    $(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -x c++ -fsyntax-only -

$(ADA_BUILD)/interface.o: $(ADA_ROOT)/interface/IADAMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -MMD -MP -c $< -o $@

$(ADA_BUILD)/input.o: $(ADA_ROOT)/service/src/ADAInputMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -MMD -MP -c $< -o $@

$(ADA_BUILD)/service.o: $(ADA_ROOT)/service/src/ADAMgr.cpp Makefile
	@mkdir -p $(dir $@)
	$(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -DTCU_ADA_SERVICE_MAIN -MMD -MP -c $< -o $@

$(ADA_BUILD)/client.cpp: tools/check_ada_ipc.py
	@mkdir -p $(dir $@)
	python3 $< --write-client $@

$(ADA_BUILD)/client.o: $(ADA_BUILD)/client.cpp Makefile
	$(CXX) $(ADA_CPPFLAGS) $(ADA_CXXFLAGS) -MMD -MP -c $< -o $@

build-ada: build-remotediag $(addprefix $(ADA_BUILD)/,interface.o input.o service.o client.o)
	$(CXX) $(ADA_BUILD)/interface.o $(ADA_BUILD)/input.o $(ADA_BUILD)/service.o $(REMOTEDIAG_BUILD)/interface.o $(BINDER_BUILD)/obj/framework/*/src/*.o -pthread -o $(ADA_BUILD)/ada-service
	$(CXX) $(ADA_BUILD)/interface.o $(ADA_BUILD)/client.o $(BINDER_BUILD)/obj/framework/*/src/*.o -pthread -o $(ADA_BUILD)/ada-client

test-ada: build-ada
	python3 tools/check_ada_ipc.py --ada-dir "$(ADA_BUILD)" --remote-dir "$(REMOTEDIAG_BUILD)" --driver "$(BINDER_BUILD)/driver"

-include $(wildcard $(REMOTEDIAG_BUILD)/*.d $(ADA_BUILD)/*.d)

# Legacy draft checks stay scoped to their original typed interfaces.
REMOTEDIAG_HEADERS := $(filter-out $(REMOTEDIAG_ROOT)/interface/IRemoteDiagV1.h $(REMOTEDIAG_ROOT)/service/include/RemoteDiagV1.h,$(REMOTEDIAG_HEADERS))
REMOTEDIAG_SOURCES := $(filter-out $(REMOTEDIAG_ROOT)/service/src/RemoteDiagV1.cpp,$(REMOTEDIAG_SOURCES))
ADA_HEADERS := $(filter-out $(ADA_ROOT)/interface/IADAV1.h $(ADA_ROOT)/service/include/ADAV1Mgr.h,$(ADA_HEADERS))
ADA_SOURCES := $(filter-out $(ADA_ROOT)/service/src/ADAV1Mgr.cpp,$(ADA_SOURCES))

include sourceCode/common/v1/build.mk
