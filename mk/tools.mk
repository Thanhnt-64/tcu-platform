CLI := diagnostic-cli core-services-cli
SLDD := sldd-daemon tcu-cli
TOOLS := $(CLI) $(SLDD)

$(OBJ)/sourceCode/tools/diagnostic_cli.o: INCLUDES := -IsourceCode/services/ada/interface
$(BIN)/diagnostic-cli: $(call api,ada) $(call objects,sourceCode/tools/diagnostic_cli.cpp)
$(BIN)/core-services-cli: $(foreach s,power vehicle-data connectivity,$(call api,$(s))) \
    $(call objects,sourceCode/tools/core_services_cli.cpp)

SLDD_DIR := sourceCode/tools/sldd
SLDD_CORE := $(call objects,$(SLDD_DIR)/interface/ISlddMgr.cpp $(SLDD_DIR)/core/CommandRegistry.cpp)
SLDD_MODULES := $(call objects,sourceCode/services/ada/sldd/ADASlddModule.cpp \
    sourceCode/services/power/sldd/PowerSlddModule.cpp) $(call api,ada) $(call api,power)
$(BIN)/sldd-daemon: $(SLDD_CORE) $(SLDD_MODULES) \
    $(call objects,$(SLDD_DIR)/daemon/SlddDaemon.cpp $(SLDD_DIR)/daemon/main.cpp)
$(BIN)/tcu-cli: $(SLDD_CORE) $(call objects,$(SLDD_DIR)/client/main.cpp)
