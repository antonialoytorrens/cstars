.PHONY: all build run create-admin swh-check origin-check export import-sql initdb locales clean help test coverage

APP             := cstars
DEBUG           ?= 0
COVERAGE        ?= 0
NO_DOTENV       ?=
I18N_LANGS      := ca en es
I18N_FALLBACK   := en
BUILD           := .objs
PROF_DIR        := $(BUILD)/prof
REPORT_DIR      ?= report

ifeq ($(origin CC),default)
CC := clang
endif
HOST_CC         ?= $(CC)
LLVM_COV        ?= llvm-cov
LLVM_PROFDATA   ?= llvm-profdata
LCOV2COBERTURA  ?= lcov2xml

CORE_SRCS        := $(wildcard src/lib/*.c src/models/*.c)
APP_SRCS         := $(CORE_SRCS) src/main.c $(wildcard src/views/*.c src/middleware/*.c src/controllers/*.c)

APP_OBJS         := $(patsubst %.c,$(BUILD)/%.o,$(APP_SRCS))
DEPS             := $(patsubst %.c,$(BUILD)/%.d,$(CORE_SRCS) src/main.c \
	$(wildcard src/views/*.c src/middleware/*.c src/controllers/*.c))

ECEWO_PKGS := ecewo ecewo-cookie ecewo-session ecewo-helmet ecewo-static
PKGS       := $(ECEWO_PKGS) libcurl sqlite3 libgit2

PKG_CFLAGS := $(shell pkg-config --cflags $(PKGS) 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs $(PKGS) 2>/dev/null)
CURL_LIBS  := $(shell pkg-config --libs libcurl 2>/dev/null)
SQLITE_LIBS := $(shell pkg-config --libs sqlite3 2>/dev/null)

# argon2 ships no pkg-config file on Debian. -lm: log() used but unrecorded.
EXTRA_LIBS := -largon2 -lm

ifeq ($(COVERAGE),1)
OPTFLAGS := -g -O0
else ifeq ($(DEBUG),1)
OPTFLAGS := -g -O0
else
OPTFLAGS := -O2 -DNDEBUG
endif

CFLAGS  += -std=c99 -D_POSIX_C_SOURCE=200809L
CFLAGS  += $(OPTFLAGS) -Wall -Wextra -Wconversion -MMD -MP
CFLAGS  += -Isrc/includes -Ivendor/optparse $(PKG_CFLAGS)
CFLAGS  += -DI18N_FALLBACK='"$(I18N_FALLBACK)"'

ifeq ($(NO_DOTENV),true)
CFLAGS  += -DCSTARS_NO_DOTENV
endif

all: build

build: $(APP)

$(APP): $(APP_OBJS)
	$(CC) -o $@ $(APP_OBJS) $(PKG_LIBS) $(EXTRA_LIBS)

$(BUILD)/%.o: %.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

run: build
	./$(APP) --serve

create-admin: $(APP)
	./$(APP) --create-admin

swh-check: $(APP)
	./$(APP) --swh-check

origin-check: $(APP)
	./$(APP) --origin-check

export: $(APP)
	./$(APP) --export

import-sql: $(APP)
	./$(APP) --import-sql $${IMPORT_SQL:-public/cstars.sql}

initdb: $(APP)
	./$(APP) --init-db

clean:
	rm -rf $(BUILD) $(APP)

locales:
	@for lang in $(I18N_LANGS); do \
		{ echo '/* Generated. Do not edit. */'; \
		  LC_ALL=C awk '/^#/||NF==0{next} {e=index($$0,"="); \
		    k=substr($$0,1,e-1); v=substr($$0,e+1); \
		    gsub(/\\/,"\\\\",v); gsub(/"/,"\\\"",v); \
		    print "{ \"" k "\", \"" v "\" },"}' po/$$lang.properties | LC_ALL=C sort; \
		} > src/includes/locales/$$lang.h; \
	done
	@{ echo '/* Generated. Do not edit. */'; \
	  for lang in $(I18N_LANGS); do \
	    echo "/** catalog_$$lang. */"; \
	    echo "static const struct i18n_pair catalog_$$lang[] = {"; \
	    echo "#include \"locales/$$lang.h\""; \
	    echo "};"; \
	  done; \
	  echo "/** catalogs. */"; \
	  echo "static const struct i18n_catalog catalogs[] = {"; \
	  for lang in $(I18N_LANGS); do \
	    echo "	{ \"$$lang\", catalog_$$lang, I18N_LEN(catalog_$$lang) },"; \
	  done; \
	  echo "};"; \
	  echo "/** locale_codes. */"; \
	  echo "static const char *const locale_codes[] = {"; \
	  for lang in $(I18N_LANGS); do \
	    echo "	\"$$lang\","; \
	  done; \
	  echo "};"; \
	} > src/includes/locales/catalogs.h

help:
	@echo "build             compile ./$(APP) (DEBUG=1 for a debug build)"
	@echo "run               build, then ./$(APP) --serve (sources .env unless NO_DOTENV=true)"
	@echo "create-admin      create the single admin (interactive)"
	@echo "swh-check         one Software Heritage sweep (sources .env unless NO_DOTENV=true)"
	@echo "origin-check      probe whether upstream origins still exist"
	@echo "export            write public/cstars.md + cstars.sql (or \$$EXPORT_DIR)"
	@echo "import-sql        restore content from public/cstars.sql (or \$$IMPORT_SQL)"
	@echo "initdb            create empty DB if missing (or \$$CSTARS_DATABASE); refuses if exists"
	@echo "locales           regenerate src/includes/locales/*.h"
	@echo "test              build and run Unity unit tests"
	@echo "coverage          clang coverage → $(REPORT_DIR)/coverage.xml (Cobertura)"
	@echo "clean             remove objects and binaries"

-include $(DEPS)

# Test suite
UNITY_SRC   := vendor/unity/unity.c
# Enable UNITY_SUPPORT_64 due to long long / INT64 asserts in 32-bit builds
TEST_CFLAGS := $(CFLAGS) -Ivendor/unity -DUNITY_SUPPORT_64
TEST_LDFLAGS :=
ifeq ($(COVERAGE),1)
TEST_CFLAGS  += -fprofile-instr-generate -fcoverage-mapping
TEST_LDFLAGS += -fprofile-instr-generate
endif
DB_LIBS     := $(SQLITE_LIBS) $(EXTRA_LIBS)

# Unit tests (no filesystem I/O)
$(BUILD)/tests/test_strutil: tests/test_strutil.c $(UNITY_SRC) \
    src/lib/strutil.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_validate: tests/test_validate.c $(UNITY_SRC) \
    src/lib/validate.c src/lib/strutil.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_wbuf: tests/test_wbuf.c $(UNITY_SRC) \
    src/lib/wbuf.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_form: tests/test_form.c $(UNITY_SRC) \
    src/lib/form.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_helpers: tests/test_helpers.c $(UNITY_SRC) \
    src/lib/helpers.c src/lib/wbuf.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_check_backoff: tests/test_check_backoff.c $(UNITY_SRC) \
    src/lib/check_backoff.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_translit: tests/test_translit.c $(UNITY_SRC) \
    src/lib/translit.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_store: tests/test_store.c $(UNITY_SRC) \
    src/lib/store.c src/lib/strutil.c src/lib/translit.c src/lib/wbuf.c \
    src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

# Model/integration tests (tmpdir fixture + SQLite)
MODEL_COMMON := src/lib/db.c src/lib/store.c src/lib/strutil.c \
    src/lib/translit.c src/lib/wbuf.c src/lib/xmalloc.c src/lib/helpers.c \
    src/lib/checker_cache.c

$(BUILD)/tests/test_source_model: tests/test_source_model.c $(UNITY_SRC) \
    src/models/source.c src/models/category.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_category_model: tests/test_category_model.c $(UNITY_SRC) \
    src/models/category.c src/models/source.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_source_filter: tests/test_source_filter.c $(UNITY_SRC) \
    src/models/source.c src/models/category.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_admin_model: tests/test_admin_model.c $(UNITY_SRC) \
    src/models/admin.c $(MODEL_COMMON)
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_i18n: tests/test_i18n.c $(UNITY_SRC) \
    src/lib/i18n.c src/lib/strutil.c src/lib/wbuf.c src/lib/xmalloc.c \
    src/lib/helpers.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_readme_sql: tests/test_readme_sql.c $(UNITY_SRC) \
    src/lib/readme.c src/models/source.c src/models/category.c \
    src/models/swh_cache.c src/models/origin_cache.c $(MODEL_COMMON) \
    src/lib/swh_client.c src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(CURL_LIBS) $(DB_LIBS)

$(BUILD)/tests/test_swh_cache_model: tests/test_swh_cache_model.c $(UNITY_SRC) \
    src/models/swh_cache.c $(MODEL_COMMON)
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_origin_cache_model: tests/test_origin_cache_model.c $(UNITY_SRC) \
    src/models/origin_cache.c $(MODEL_COMMON)
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_envfile: tests/test_envfile.c $(UNITY_SRC) \
    src/lib/envfile.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_url_set: tests/test_url_set.c $(UNITY_SRC) \
    src/lib/url_set.c src/models/source.c src/models/category.c \
    src/models/swh_cache.c $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_xmalloc: tests/test_xmalloc.c $(UNITY_SRC) \
    src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^

$(BUILD)/tests/test_swh_client: tests/test_swh_client.c $(UNITY_SRC) \
    src/lib/swh_client.c src/lib/helpers.c src/lib/wbuf.c src/lib/xmalloc.c \
    src/lib/strutil.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(CURL_LIBS)

$(BUILD)/tests/test_origin_client: tests/test_origin_client.c $(UNITY_SRC) \
    src/lib/origin_client.c src/lib/strutil.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) $(TEST_LDFLAGS) -o $@ $^ $(shell pkg-config --libs libgit2 2>/dev/null)

TEST_BINS := \
    $(BUILD)/tests/test_strutil \
    $(BUILD)/tests/test_validate \
    $(BUILD)/tests/test_wbuf \
    $(BUILD)/tests/test_form \
    $(BUILD)/tests/test_helpers \
    $(BUILD)/tests/test_check_backoff \
    $(BUILD)/tests/test_translit \
    $(BUILD)/tests/test_store \
    $(BUILD)/tests/test_source_model \
    $(BUILD)/tests/test_source_filter \
    $(BUILD)/tests/test_category_model \
    $(BUILD)/tests/test_admin_model \
    $(BUILD)/tests/test_swh_cache_model \
    $(BUILD)/tests/test_origin_cache_model \
    $(BUILD)/tests/test_i18n \
    $(BUILD)/tests/test_readme_sql \
    $(BUILD)/tests/test_envfile \
    $(BUILD)/tests/test_url_set \
    $(BUILD)/tests/test_xmalloc \
    $(BUILD)/tests/test_swh_client \
    $(BUILD)/tests/test_origin_client

test: $(TEST_BINS)
	@mkdir -p $(PROF_DIR)
	@passed=0; failed=0; \
	for t in $(TEST_BINS); do \
		if [ "$(COVERAGE)" = "1" ]; then \
			export LLVM_PROFILE_FILE="$(CURDIR)/$(PROF_DIR)/$$(basename $$t).profraw"; \
		fi; \
		if $$t; then passed=$$((passed+1)); else failed=$$((failed+1)); fi; \
	done; \
	echo ""; echo "Results: $$passed passed, $$failed failed."; \
	[ "$$failed" = "0" ]

coverage:
	$(MAKE) clean
	env -u CFLAGS -u LDFLAGS $(MAKE) COVERAGE=1 CC=$(HOST_CC) test
	@mkdir -p $(REPORT_DIR) $(PROF_DIR)
	$(LLVM_PROFDATA) merge -sparse $(PROF_DIR)/*.profraw \
		-o $(PROF_DIR)/coverage.profdata
	$(LLVM_COV) export -format=lcov \
		-instr-profile=$(PROF_DIR)/coverage.profdata \
		$(addprefix -object=,$(TEST_BINS)) \
		> $(REPORT_DIR)/coverage.lcov
	$(LCOV2COBERTURA) -b $(CURDIR) \
		-e '^(tests|vendor|\.objs)/' \
		-o $(REPORT_DIR)/coverage.xml \
		$(REPORT_DIR)/coverage.lcov
	@echo "coverage: wrote $(REPORT_DIR)/coverage.xml"

# --- SonarQube ---
SCAN_STD ?= c99
# Include ecewo/system headers so cppcheck/sonar-cxx resolve external includes
# (same idea as portfolio: pass real -I paths instead of ignoring missingInclude).
comma := ,
PKG_SCAN_CFLAGS := $(shell pkg-config --cflags-only-I $(PKGS) 2>/dev/null)
CLANG_RESOURCE_INCLUDE := $(shell $(CC) -print-resource-dir 2>/dev/null)/include
DEB_HOST_MULTIARCH := $(shell dpkg-architecture -qDEB_HOST_MULTIARCH 2>/dev/null)
# Strip -I for sonar.cxx.includeDirectories (comma-separated).
PKG_SCAN_INCDIRS := $(shell pkg-config --cflags-only-I $(PKGS) 2>/dev/null | tr ' ' '\n' | sed -n 's/^-I//p' | paste -sd, -)
SCAN_INCLUDES ?= -Isrc/includes -Ivendor/optparse $(PKG_SCAN_CFLAGS) \
	-I/usr/include -I/usr/include/$(DEB_HOST_MULTIARCH) \
	-I$(CLANG_RESOURCE_INCLUDE)
SONAR_CXX_INCLUDES ?= src,src/includes$(if $(PKG_SCAN_INCDIRS),$(comma)$(PKG_SCAN_INCDIRS)),/usr/include,/usr/include/$(DEB_HOST_MULTIARCH),$(CLANG_RESOURCE_INCLUDE)

ifneq ($(NO_DOTENV),true)
ifneq (,$(wildcard ./.env))
include .env
export
endif
endif

include scan.mk
