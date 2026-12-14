CXX ?= c++
CONFIG_ROOT := sourceCode/services/configuration
CONFIG_CPPFLAGS := -I$(CONFIG_ROOT)/interface/include -I$(CONFIG_ROOT)/service/include
CONFIG_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror
CONFIG_HEADERS := $(wildcard $(CONFIG_ROOT)/interface/include/tcu/config/*.hpp) \
                  $(wildcard $(CONFIG_ROOT)/service/include/tcu/config/service/*.hpp)

.PHONY: check-config-declarations
.DEFAULT_GOAL := check-config-declarations

# Syntax-only: no executable, business method bodies or third-party integration.
check-config-declarations:
	@set -e; for config_header in $(CONFIG_HEADERS); do \
	    printf '#include "%s"\n' "$$config_header" | \
	    $(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -fsyntax-only $(CONFIG_ROOT)/service/src/declaration_check.cpp
