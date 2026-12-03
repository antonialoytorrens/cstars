.PHONY: all build run create-admin swh-check export import-sql locales clean help test

APP             := cstars
DEBUG           ?= 0
NO_DOTENV       ?=
BUILD           := .objs

CORE_SRCS        := $(wildcard src/lib/*.c src/models/*.c)
APP_SRCS         := $(CORE_SRCS) src/main.c $(wildcard src/views/*.c src/middleware/*.c src/controllers/*.c)

APP_OBJS         := $(patsubst %.c,$(BUILD)/%.o,$(APP_SRCS))
DEPS             := $(patsubst %.c,$(BUILD)/%.d,$(CORE_SRCS) src/main.c \
	$(wildcard src/views/*.c src/middleware/*.c src/controllers/*.c))

ECEWO_PKGS := ecewo ecewo-cookie ecewo-session ecewo-helmet ecewo-static
PKGS       := $(ECEWO_PKGS) libcurl sqlite3

PKG_CFLAGS := $(shell pkg-config --cflags $(PKGS) 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs $(PKGS) 2>/dev/null)
CURL_LIBS  := $(shell pkg-config --libs libcurl 2>/dev/null)
SQLITE_LIBS := $(shell pkg-config --libs sqlite3 2>/dev/null)

# argon2 ships no pkg-config file on Debian. -lm: log() used but unrecorded.
EXTRA_LIBS := -largon2 -lm

ifeq ($(DEBUG),1)
OPTFLAGS := -g -O0
else
OPTFLAGS := -O2 -DNDEBUG
endif

CFLAGS  += -std=c99 -D_POSIX_C_SOURCE=200809L
CFLAGS  += $(OPTFLAGS) -Wall -Wextra -Wconversion -MMD -MP
CFLAGS  += -Isrc/includes -Ivendor/optparse $(PKG_CFLAGS)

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

export: $(APP)
	./$(APP) --export

import-sql: $(APP)
	./$(APP) --import-sql $${IMPORT_SQL:-public/cstars.sql}

clean:
	rm -rf $(BUILD) $(APP)

# Compile gettext catalogs (requires gettext msgfmt).
locales:
	@for lang in en ca es; do \
		mkdir -p locale/$$lang/LC_MESSAGES; \
		msgfmt -o locale/$$lang/LC_MESSAGES/cstars.mo po/$$lang.po; \
	done
	@echo "locales: compiled en ca es"

help:
	@echo "build             compile ./$(APP) (DEBUG=1 for a debug build)"
	@echo "run               build, then ./$(APP) --serve (sources .env unless NO_DOTENV=true)"
	@echo "create-admin      create the single admin (interactive)"
	@echo "swh-check         one Software Heritage sweep (sources .env unless NO_DOTENV=true)"
	@echo "export            write public/cstars.md + cstars.sql (or \$$EXPORT_DIR)"
	@echo "import-sql        restore content from public/cstars.sql (or \$$IMPORT_SQL)"
	@echo "locales           compile po/*.po into locale/*/LC_MESSAGES/*.mo"
	@echo "clean             remove objects and binaries"

-include $(DEPS)

# Test suite
UNITY_SRC   := vendor/unity/unity.c
# Enable UNITY_SUPPORT_64 due to long long / INT64 asserts in 32-bit builds
TEST_CFLAGS := $(CFLAGS) -Ivendor/unity -DUNITY_SUPPORT_64
DB_LIBS     := $(SQLITE_LIBS) $(EXTRA_LIBS)

# Unit tests (no filesystem I/O)
$(BUILD)/tests/test_strutil: tests/test_strutil.c $(UNITY_SRC) \
    src/lib/strutil.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_validate: tests/test_validate.c $(UNITY_SRC) \
    src/lib/validate.c src/lib/strutil.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_wbuf: tests/test_wbuf.c $(UNITY_SRC) \
    src/lib/wbuf.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_form: tests/test_form.c $(UNITY_SRC) \
    src/lib/form.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_helpers: tests/test_helpers.c $(UNITY_SRC) \
    src/lib/helpers.c src/lib/wbuf.c src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_check_backoff: tests/test_check_backoff.c $(UNITY_SRC) \
    src/lib/check_backoff.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_translit: tests/test_translit.c $(UNITY_SRC) \
    src/lib/translit.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_store: tests/test_store.c $(UNITY_SRC) \
    src/lib/store.c src/lib/strutil.c src/lib/translit.c src/lib/wbuf.c \
    src/lib/xmalloc.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

# Model/integration tests (tmpdir fixture + SQLite)
MODEL_COMMON := src/lib/db.c src/lib/store.c src/lib/strutil.c \
    src/lib/translit.c src/lib/wbuf.c src/lib/xmalloc.c src/lib/helpers.c

$(BUILD)/tests/test_source_model: tests/test_source_model.c $(UNITY_SRC) \
    src/models/source.c src/models/category.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_category_model: tests/test_category_model.c $(UNITY_SRC) \
    src/models/category.c src/models/source.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_source_filter: tests/test_source_filter.c $(UNITY_SRC) \
    src/models/source.c src/models/category.c src/models/swh_cache.c \
    $(MODEL_COMMON) src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_admin_model: tests/test_admin_model.c $(UNITY_SRC) \
    src/models/admin.c $(MODEL_COMMON)
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(DB_LIBS)

$(BUILD)/tests/test_i18n_gettext: tests/test_i18n_gettext.c $(UNITY_SRC) \
    src/lib/i18n.c src/lib/strutil.c src/lib/wbuf.c src/lib/xmalloc.c \
    src/lib/helpers.c src/lib/store.c src/lib/translit.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^

$(BUILD)/tests/test_readme_sql: tests/test_readme_sql.c $(UNITY_SRC) \
    src/lib/readme.c src/models/source.c src/models/category.c \
    src/models/swh_cache.c $(MODEL_COMMON) src/lib/swh_client.c \
    src/lib/validate.c
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(CURL_LIBS) $(DB_LIBS)

$(BUILD)/tests/test_swh_cache_model: tests/test_swh_cache_model.c $(UNITY_SRC) \
    src/models/swh_cache.c $(MODEL_COMMON)
	@mkdir -p $(@D)
	$(CC) $(TEST_CFLAGS) -o $@ $^ $(DB_LIBS)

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
    $(BUILD)/tests/test_i18n_gettext \
    $(BUILD)/tests/test_readme_sql

test: $(TEST_BINS)
	@passed=0; failed=0; \
	for t in $(TEST_BINS); do \
		if $$t; then passed=$$((passed+1)); else failed=$$((failed+1)); fi; \
	done; \
	echo ""; echo "Results: $$passed passed, $$failed failed."; \
	[ "$$failed" = "0" ]

# --- SonarQube ---
SCAN_STD ?= c99
SCAN_INCLUDES ?= -Isrc/includes -Ivendor/optparse

ifneq ($(NO_DOTENV),true)
ifneq (,$(wildcard ./.env))
include .env
export
endif
endif

include scan.mk
