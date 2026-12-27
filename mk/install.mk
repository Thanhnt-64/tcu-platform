# Stage into a private root by default. Image builders supply their own DESTDIR.
DESTDIR ?= $(OUT)/stage
PREFIX ?= /usr
prefix ?= $(PREFIX)
bindir ?= $(prefix)/bin
INSTALL ?= install

.PHONY: install install-runtime install-tools install-all check-destdir
install: install-runtime
install-runtime: $(addprefix install-,$(RUNTIME))
install-tools: $(addprefix install-,$(TOOLS))
install-all: install-runtime install-tools

check-destdir:
	@test -n "$(strip $(DESTDIR))" && test "$(abspath $(DESTDIR))" != / || \
	    { echo "Use DESTDIR=<staging directory> to install outside the host root." >&2; exit 2; }
	@case "$(bindir)/" in *'/../'*) exit 2;; /*) ;; *) echo 'bindir must be an absolute target path' >&2; exit 2;; esac

INSTALL_TARGETS := $(addprefix install-,$(RUNTIME) $(TOOLS))
.PHONY: $(INSTALL_TARGETS)
$(INSTALL_TARGETS): install-%: $(BIN)/% | check-destdir
	$(INSTALL) -D -m 0755 "$<" "$(DESTDIR)$(bindir)/$*"

# Test the real installation recipes with an isolated staging root.
.PHONY: check-install
check-install: all
	+@set -eu; stage=$$(mktemp -d); trap 'rm -rf "$$stage"' EXIT; \
	    verify() { \
	        dir=$$1; shift; \
	        test "$$(find "$$dir" -mindepth 1 | wc -l)" -eq "$$#"; \
	        for name do \
	            test -f "$$dir/$$name" && test ! -L "$$dir/$$name" && \
	            test "$$(stat -c %a "$$dir/$$name")" = 755 && \
	            cmp "$(BIN)/$$name" "$$dir/$$name" || exit 1; \
	        done; \
	    }; \
	    $(MAKE) --no-print-directory install DESTDIR="$$stage" bindir=/usr/bin; \
	    verify "$$stage/usr/bin" $(RUNTIME); \
	    $(MAKE) --no-print-directory install-tools DESTDIR="$$stage" bindir=/opt/tcu/bin; \
	    verify "$$stage/opt/tcu/bin" $(TOOLS); \
	    echo "PASS runtime and tools installed separately"
