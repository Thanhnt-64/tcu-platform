# Each service contributes one interface and one executable. List imported
# interfaces explicitly so callers never link another service's private code.
SERVICES := mcu diagnostic remotediag ada power vehicle-data connectivity
SERVICE_BINS := $(addsuffix -service,$(SERVICES))
RUNTIME := driver $(SERVICE_BINS)

ada_DEPS := remotediag mcu
remotediag_DEPS := mcu diagnostic
vehicle-data_DEPS := power

service_dir = sourceCode/services/$(1)
implementation = $(call service_dir,$(1))$(if $(filter ada,$(1)),,/service)
api = $(call objects,$(wildcard $(call service_dir,$(1))/interface/*.cpp))

define service_rules
$(OBJ)/sourceCode/services/$(1)/%: INCLUDES := -I$(call implementation,$(1))/include \
    $(foreach dep,$(1) $($(1)_DEPS),-I$(call service_dir,$(dep))/interface)
$(BIN)/$(1)-service: $(call objects,$(wildcard $(call implementation,$(1))/src/*.cpp)) \
    $(foreach dep,$(1) $($(1)_DEPS),$(call api,$(dep)))
endef
$(foreach service,$(SERVICES),$(eval $(call service_rules,$(service))))

# Only snapshots and content fingerprints need libcrypto.
$(addprefix $(BIN)/,mcu-service diagnostic-service power-service connectivity-service): private LIBS := -lcrypto
