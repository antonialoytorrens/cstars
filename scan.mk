#!/usr/bin/make -f
# scan.mk - static analysis + SonarQube (sonar-cxx) for C/C++ projects

REPORT_DIR ?= report
SRC_DIRS ?= src
SCAN_STD ?= c99
SONAR_SCANNER ?= sonar-scanner
FLAWFINDER ?= flawfinder
CC ?= clang

# Prefer project-provided SCAN_INCLUDES; otherwise derive from pkg-config + clang resource dir.
PKG_SCAN_CFLAGS ?= $(shell pkg-config --cflags-only-I $(PKGS) 2>/dev/null)
CLANG_RESOURCE_INCLUDE ?= $(shell $(CC) -print-resource-dir 2>/dev/null)/include
SCAN_INCLUDES ?= -Isrc/includes -Ivendor/optparse $(PKG_SCAN_CFLAGS) \
	-I/usr/include -I/usr/include/$(shell dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null) \
	-I$(CLANG_RESOURCE_INCLUDE)

# Same paths for sonar-cxx (comma-separated, no -I).
SONAR_CXX_INCLUDES ?= src,src/includes,/usr/include,/usr/include/$(shell dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null),$(CLANG_RESOURCE_INCLUDE)

ifneq ($(NO_DOTENV),true)
ifneq (,$(wildcard ./.env))
include .env
export
endif
endif

.PHONY: scan-cppcheck scan-clang-tidy scan-flawfinder scan-coverage scan-sonar sonarqube scan-clean scan-help

scan-cppcheck:
	@mkdir -p $(REPORT_DIR)
	-cppcheck --enable=all --xml --xml-version=2 \
		--suppress=missingIncludeSystem \
		--suppress=checkersReport \
		--suppress=toomanyconfigs \
		--suppress=normalCheckLevelMaxBranches \
		--suppress=syntaxError \
		--suppress=resourceLeak:src/lib/envfile.c \
		--suppress=nullPointerOutOfResources:src/lib/envfile.c \
		--suppress=staticFunction:src/middleware/csrf.c \
		--suppress=*:tests/* \
		--suppress=*:vendor/* \
		--language=c --std=$(SCAN_STD) \
		$(SCAN_INCLUDES) \
		$(SRC_DIRS) tests 2> $(REPORT_DIR)/cppcheck-report.xml

scan-clang-tidy:
	@mkdir -p $(REPORT_DIR)
	-find $(SRC_DIRS) \( -name '*.c' -o -name '*.cpp' \) -print \
		| xargs -r clang-tidy \
			--header-filter='(.*/)?src/.*' \
			-- $(SCAN_INCLUDES) \
		> $(REPORT_DIR)/clang-tidy-report.txt 2>&1 || true

scan-flawfinder:
	@mkdir -p $(REPORT_DIR)
	-$(FLAWFINDER) --minlevel=4 --sarif $(SRC_DIRS) \
		> $(REPORT_DIR)/flawfinder-report.sarif
	python3 -c "import json,sys; p=sys.argv[1]; d=json.load(open(p)); \
[r.__setitem__('results',[x for x in r.get('results') or [] if (x.get('rank') or 0)>=0.8]) for r in d.get('runs') or []]; \
json.dump(d, open(p,'w'))" $(REPORT_DIR)/flawfinder-report.sarif

scan-coverage:
	@mkdir -p $(REPORT_DIR)
	$(MAKE) coverage

scan-sonar: scan-cppcheck scan-flawfinder scan-coverage
	$(SONAR_SCANNER) \
		-Dsonar.token=$(SONAR_TOKEN) \
		-Dsonar.host.url=$(SONAR_HOST_URL) \
		-Dsonar.projectKey=$(SONAR_PROJECT_KEY) \
		-Dsonar.cxx.includeDirectories=$(SONAR_CXX_INCLUDES)

sonarqube: scan-sonar

scan-clean:
	rm -rf $(REPORT_DIR)

scan-help:
	@echo "scan-cppcheck scan-clang-tidy scan-flawfinder scan-coverage scan-sonar sonarqube scan-clean"
