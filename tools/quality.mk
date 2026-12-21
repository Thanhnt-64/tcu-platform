.PHONY: format format-check architecture-check review-check install-hooks
format:
	python3 tools/format_code.py
format-check:
	python3 tools/format_code.py --check
architecture-check:
	python3 tools/check_architecture.py
review-check: format-check architecture-check
	python3 tools/check_specs.py
	git diff --check
	git diff --cached --check
install-hooks:
	git config --local core.hooksPath .githooks
