CXX ?= c++
CONFIG_CPPFLAGS := -Iinterfaces/configuration/include -Iservices/configuration/include
CONFIG_CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -Werror
CONFIG_HEADERS := $(wildcard interfaces/configuration/include/tcu/config/*.hpp) \
                  $(wildcard services/configuration/include/tcu/config/service/*.hpp)

.PHONY: check-config-declarations
.DEFAULT_GOAL := check-config-declarations

# Syntax-only: no executable, business method bodies or third-party integration.
check-config-declarations:
	@set -e; for config_header in $(CONFIG_HEADERS); do \
	    printf '#include "%s"\n' "$$config_header" | \
	    $(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -I. -x c++ -fsyntax-only -; \
	done
	$(CXX) $(CONFIG_CPPFLAGS) $(CONFIG_CXXFLAGS) -fsyntax-only services/configuration/src/declaration_check.cpp
