# Copyright (C) 2024, The Valkey contributors
# All rights reserved.
# SPDX-License-Identifier: BSD-3-Clause

# Builds the man pages from the pages in this directory and in the docs/ of
# each module repo it finds. Run from the top of the repo: make -C docs man

# The Valkey repo, which holds the command JSON files and the module API.
VALKEY_ROOT = ..

# Version info
VERSION ?= $(shell sed -n 's/^.define VALKEY_VERSION "\(.*\)"$$/\1/p' $(VALKEY_ROOT)/src/version.h)
DATE ?= $(shell git log -1 --format=%cs 2>/dev/null || date +%F)

# Paths to the module repos. Each one has its pages in docs/commands/ and docs/topics/.
VALKEY_BLOOM_ROOT ?= ../../valkey-bloom
VALKEY_JSON_ROOT ?= ../../valkey-json
VALKEY_SEARCH_ROOT ?= ../../valkey-search
VALKEY_LARGE_OBJECT_ROOT ?= ../../valkey-large-object
VALKEY_LDAP_ROOT ?= ../../valkey-ldap

# Where to install man pages
INSTALL_MAN_DIR ?= /usr/local/share/man

# Where to put the generated pages.
BUILD_DIR ?= _build
MAN_DIR ?= $(BUILD_DIR)/man

# -----------------------------------

.PHONY: all man clean distclean install uninstall

all: man

# ---- Sanity check ----

ifeq ("$(wildcard $(VALKEY_BLOOM_ROOT))","")
    $(info Valkey bloom variable pointed to nothing, skipping bloom filter commands and topics)
endif

ifeq ("$(wildcard $(VALKEY_JSON_ROOT))","")
    $(info Valkey JSON variable pointed to nothing, skipping valkey-json commands and topics)
endif

ifeq ("$(wildcard $(VALKEY_SEARCH_ROOT))","")
    $(info Valkey Search variable pointed to nothing, skipping valkey-search commands and topics)
endif

ifeq ("$(wildcard $(VALKEY_LARGE_OBJECT_ROOT))","")
    $(info Valkey Large Object variable pointed to nothing, skipping valkey-large-object commands and topics)
endif

ifeq ("$(wildcard $(VALKEY_LDAP_ROOT))","")
    $(info Valkey LDAP variable pointed to nothing, skipping valkey-ldap topics)
endif

ifeq ("$(shell which ruby)","")
    $(info Ruby not found, skipping the module API reference)
endif

ifeq ("$(shell which pandoc)","")
    $(error Please install pandoc)
endif

# ---- Source files ----

module_roots = $(VALKEY_BLOOM_ROOT) $(VALKEY_JSON_ROOT) $(VALKEY_SEARCH_ROOT) \
               $(VALKEY_LARGE_OBJECT_ROOT) $(VALKEY_LDAP_ROOT)

# The files in $(1)/ here and in every module repo's docs/$(1)/, named $(1)/<file>.
docs_in = $(sort $(wildcard $(1)/*) $(foreach root,$(module_roots),$(patsubst $(root)/docs/%,%,$(wildcard $(root)/docs/$(1)/*))))
# The file for $(1), e.g. topics/index.md: this directory's $(1), else the first module
# repo's docs/$(1), else the generated $(BUILD_DIR)/$(1).
doc_path = $(firstword $(wildcard $(1) $(module_roots:%=%/docs/$(1))) $(BUILD_DIR)/$(1))

# The module API reference is generated from src/module.c.
ifneq ("$(shell which ruby)","")
    generated_topics = topics/modules-api-ref.md
endif

documented_commands = $(filter %.md,$(call docs_in,commands))
commands_json_files = $(wildcard $(VALKEY_ROOT)/src/commands/*.json)

bloom_commands_json_files = $(wildcard $(VALKEY_BLOOM_ROOT)/src/commands/*.json)
valkey_json_commands_json_files = $(wildcard $(VALKEY_JSON_ROOT)/src/commands/*.json)
valkey_search_commands_json_files = $(wildcard $(VALKEY_SEARCH_ROOT)/src/commands/*.json)
valkey_large_object_commands_json_files = $(wildcard $(VALKEY_LARGE_OBJECT_ROOT)/src/commands/*.json)
existing_commands = $(commands_json_files:$(VALKEY_ROOT)/src/commands/%.json=commands/%.md) \
                    $(bloom_commands_json_files:$(VALKEY_BLOOM_ROOT)/src/commands/%.json=commands/%.md) \
                    $(valkey_json_commands_json_files:$(VALKEY_JSON_ROOT)/src/commands/%.json=commands/%.md) \
                    $(valkey_search_commands_json_files:$(VALKEY_SEARCH_ROOT)/src/commands/%.json=commands/%.md) \
                    $(valkey_large_object_commands_json_files:$(VALKEY_LARGE_OBJECT_ROOT)/src/commands/%.json=commands/%.md)

topics   = $(call docs_in,topics) $(generated_topics)
commands = $(filter $(existing_commands),$(documented_commands))

topics_md   = $(filter %.md,$(topics))

# ---- Temp files ----

# JSON files for the commands that have a .md file (excluding undocumented commands).
json_for_documented_commands = \
    $(patsubst commands/%.md,$(VALKEY_ROOT)/src/commands/%.json,$(filter $(commands_json_files:$(VALKEY_ROOT)/src/commands/%.json=commands/%.md),$(commands))) \
    $(patsubst commands/%.md,$(VALKEY_BLOOM_ROOT)/src/commands/%.json,$(filter $(bloom_commands_json_files:$(VALKEY_BLOOM_ROOT)/src/commands/%.json=commands/%.md),$(commands))) \
    $(patsubst commands/%.md,$(VALKEY_JSON_ROOT)/src/commands/%.json,$(filter $(valkey_json_commands_json_files:$(VALKEY_JSON_ROOT)/src/commands/%.json=commands/%.md),$(commands)))\
    $(patsubst commands/%.md,$(VALKEY_SEARCH_ROOT)/src/commands/%.json,$(filter $(valkey_search_commands_json_files:$(VALKEY_SEARCH_ROOT)/src/commands/%.json=commands/%.md),$(commands))) \
    $(patsubst commands/%.md,$(VALKEY_LARGE_OBJECT_ROOT)/src/commands/%.json,$(filter $(valkey_large_object_commands_json_files:$(VALKEY_LARGE_OBJECT_ROOT)/src/commands/%.json=commands/%.md),$(commands)))

$(BUILD_DIR)/.commands-per-group.json: $(VALKEY_ROOT)/src/commands/. utils/build-command-groups.py | $(BUILD_DIR)
	utils/build-command-groups.py $(json_for_documented_commands) > $@~~
	mv $@~~ $@
$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/topics/modules-api-ref.md: $(VALKEY_ROOT)/src/module.c $(VALKEY_ROOT)/utils/generate-module-api-doc.rb
	mkdir -p $(@D)
	cd $(VALKEY_ROOT) && ruby -E UTF-8 utils/generate-module-api-doc.rb > $(abspath $@~~)
	mv $@~~ $@

# The rules below find their sources with doc_path.
.SECONDEXPANSION:

# ---- Man pages (make man) ----

# Split topics into configs, programs and topics
progs = valkey-cli valkey-server valkey-benchmark valkey-sentinel valkey-check-rdb valkey-check-aof
programs = $(progs:valkey-%=topics/%.md)
configs = topics/valkey.conf.md

# Define the base directories where valkey commands can come from
VALKEY_ROOTS := $(VALKEY_ROOT) $(VALKEY_BLOOM_ROOT) $(VALKEY_SEARCH_ROOT) $(VALKEY_LARGE_OBJECT_ROOT)

man1_src = $(filter $(programs),$(topics_md))
man3_src = $(commands)
man5_src = $(filter $(configs),$(topics_md))
man7_src = $(filter-out $(programs) $(configs) topics/index.md,$(topics_md))

# Target man pages
man1     = $(man1_src:topics/%.md=$(MAN_DIR)/man1/valkey-%.1.gz)
man3     = $(man3_src:commands/%.md=$(MAN_DIR)/man3/%.3valkey.gz)
man5     = $(man5_src:topics/%.md=$(MAN_DIR)/man5/%.5.gz)
man7     = $(man7_src:topics/%.md=$(MAN_DIR)/man7/valkey-%.7.gz) $(MAN_DIR)/man7/valkey-commands.7.gz $(MAN_DIR)/man7/valkey.7.gz

man_targets = $(man1) $(man3) $(man5) $(man7)

$(man1): | $(MAN_DIR)/man1
$(man3): | $(MAN_DIR)/man3
$(man5): | $(MAN_DIR)/man5
$(man7): | $(MAN_DIR)/man7
$(MAN_DIR)/man1 $(MAN_DIR)/man3 $(MAN_DIR)/man5 $(MAN_DIR)/man7:
	mkdir -p $@

man_scripts = utils/preprocess-markdown.py utils/command_syntax.py utils/links-to-man.py
to_man = pandoc -s --to man - | gzip -

$(MAN_DIR)/man1/valkey-%.1.gz: $$(call doc_path,topics/$$*.md) $(man_scripts)
	utils/preprocess-markdown.py --man --page-type program \
	 --version $(VERSION) --date $(DATE) $< \
	 | utils/links-to-man.py - | $(to_man) > $@
$(MAN_DIR)/man3/%.3valkey.gz: $$(call doc_path,commands/$$*.md) $(BUILD_DIR)/.commands-per-group.json $(man_scripts)
	$(eval VALKEY_ROOTS := $(VALKEY_ROOT) $(VALKEY_JSON_ROOT) $(VALKEY_BLOOM_ROOT) $(VALKEY_SEARCH_ROOT) $(VALKEY_LARGE_OBJECT_ROOT))
	$(eval FINAL_ROOT := $(firstword $(foreach root,$(VALKEY_ROOTS),$(if $(wildcard $(root)/src/commands/$*.json),$(root)))))
	$(if $(FINAL_ROOT),,$(eval FINAL_ROOT := $(lastword $(VALKEY_ROOTS))))
		utils/preprocess-markdown.py --man --page-type command \
		--version $(VERSION) --date $(DATE) \
		--commands-per-group-json $(BUILD_DIR)/.commands-per-group.json \
		--valkey-root $(FINAL_ROOT) $< \
		| utils/links-to-man.py --is-command-page - | $(to_man) > $@
$(MAN_DIR)/man5/%.5.gz: $$(call doc_path,topics/$$*.md) $(man_scripts)
	utils/preprocess-markdown.py --man --page-type config \
	 --version $(VERSION) --date $(DATE) $< \
	 | utils/links-to-man.py - | $(to_man) > $@
$(MAN_DIR)/man7/valkey-%.7.gz: $$(call doc_path,topics/$$*.md) $(man_scripts)
	utils/preprocess-markdown.py --man --page-type topic \
	 --version $(VERSION) --date $(DATE) $< \
	 | utils/links-to-man.py - | $(to_man) > $@
$(MAN_DIR)/man7/valkey.7.gz: topics/index.md $(man_scripts)
	utils/preprocess-markdown.py --man --page-type topic \
	 --version $(VERSION) --date $(DATE) $< \
	 | utils/links-to-man.py - | $(to_man) > $@
$(MAN_DIR)/man7/valkey-commands.7.gz: $(BUILD_DIR)/.commands-per-group.json groups.json utils/build-command-index.py
	utils/build-command-index.py --man \
	 --version $(VERSION) --date $(DATE) \
	 --groups-json groups.json \
	 --commands-per-group-json $(BUILD_DIR)/.commands-per-group.json \
	 | $(to_man) > $@

.PHONY: install-man uninstall-man
install-man: man | $(INSTALL_MAN_DIR)/man1 $(INSTALL_MAN_DIR)/man3 $(INSTALL_MAN_DIR)/man5 $(INSTALL_MAN_DIR)/man7
	cp $(MAN_DIR)/man1/valkey*.1.gz $(INSTALL_MAN_DIR)/man1/
	cp $(MAN_DIR)/man3/*.3valkey.gz $(INSTALL_MAN_DIR)/man3/
	cp $(MAN_DIR)/man5/valkey*.5.gz $(INSTALL_MAN_DIR)/man5/
	cp $(MAN_DIR)/man7/valkey*.7.gz $(INSTALL_MAN_DIR)/man7/

$(INSTALL_MAN_DIR)/man1 $(INSTALL_MAN_DIR)/man3 $(INSTALL_MAN_DIR)/man5 $(INSTALL_MAN_DIR)/man7:
	mkdir -p $@

uninstall-man:
	rm -f $(INSTALL_MAN_DIR)/man1/valkey*.1*
	rm -f $(INSTALL_MAN_DIR)/man3/*.3valkey*
	rm -f $(INSTALL_MAN_DIR)/man4/valkey*.4*
	rm -f $(INSTALL_MAN_DIR)/man5/valkey*.5*
	rm -f $(INSTALL_MAN_DIR)/man7/valkey*.7*

# -------

man: $(man_targets)

clean:
	rm -f $(man_targets) $(BUILD_DIR)/.commands-per-group.json $(BUILD_DIR)/topics/modules-api-ref.md
distclean:
	rm -rf $(BUILD_DIR)

install: install-man

uninstall: uninstall-man
