CC = cc
PYTHON = python3
CFLAGS = -std=c99 -O1 -g -Wall -Wextra -Werror
SANITIZERS = -fsanitize=address,undefined -fno-omit-frame-pointer
BUILD_DIR = build

.PHONY: check check-language check-menu-text check-language-catalog check-font check-peripherals check-arabic check-menu-assets check-menu-build-assets check-host-tools check-native-save check-firmware-save check-mcu-save check-save-endian check-web-save check-web-save-browser check-web-save-capacity check-web-save-append check-web-cover check-web-cover-browser check-web-cover-capacity clean

check: check-language check-language-collision check-menu-text check-menu-binary check-language-catalog check-font check-peripherals check-arabic check-host-tools check-native-save check-firmware-save check-mcu-save check-mcu-diskio check-native-cover check-cover-display check-menu-safety check-gif check-mcu-shrink check-file-transfer check-cdc-command-buffer check-audio check-uart check-config check-fatfs check-save-endian check-web-save check-web-cover check-cdgfix

.PHONY: check-cdgfix
check-cdgfix:
	$(PYTHON) -B -m unittest discover -s . -p 'test_cdgfix*.py' -v

.PHONY: check-audio
check-audio:
	$(PYTHON) -B -m unittest discover -s . -p 'test_audio_*.py' -v

.PHONY: check-uart
check-uart:
	$(PYTHON) -B -m unittest discover -s . -p test_uart_tx.py -v

.PHONY: check-menu-safety
check-menu-safety:
	$(PYTHON) -B -m unittest discover -s . -p test_menu_button_up.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_button_down.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_language_startup.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_scu_dma.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_selection_dma.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_scsp.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_palette.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_timer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_sci_timeout.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_lines.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_clock.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_repeat_transport.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cdplayer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_power.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_clock_reset.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_queries.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_auth_event.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_shell_bounds.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_shell_arity.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_transfer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_initialization.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_cd_boot_handoff.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_vdp1_order.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_launch_errors.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_bin_browser.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_rom.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_overlay_rom.py -v

.PHONY: check-gif
check-gif:
	$(PYTHON) -B -m unittest discover -s . -p 'test_gif_*.py' -v

.PHONY: check-mcu-shrink
check-mcu-shrink:
	$(PYTHON) -B -m unittest discover -s . -p test_rtx_profile.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_rtx_timeouts.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_rtx_pool.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_image_suffix.py -v

check: check-mcu-startup
check: check-sector-overlay

.PHONY: check-sector-overlay
check-sector-overlay:
	$(PYTHON) -B -m unittest discover -s . -p 'test_sector_overlay*.py' -v

.PHONY: check-mcu-startup
check-mcu-startup:
	$(PYTHON) -B -m unittest discover -s . -p test_mcu_startup_registers.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_retained_boot_loader.py -v

.PHONY: check-file-transfer
check-file-transfer:
	$(PYTHON) -B -m unittest discover -s . -p test_file_transfer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_word_access.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_file_transfer.py -v
	SAROO_TEST_OWNER_TRANSPORT=1 $(PYTHON) -B -m unittest discover -s . -p test_menu_file_transfer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_file_ram.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_file_cache.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_file_ack.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_save_owner_protocol.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_command_completion.py -v

.PHONY: check-cdc-command-buffer
check-cdc-command-buffer:
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_subheader.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_replies.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_copy.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_filter.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_metadata.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_connections.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_routing.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_put.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_bounds.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_read_ownership.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_sector_input.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_input_preemption.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_retired_worker.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_pause_publication.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_directory.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_file_info_wire.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_xa.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_drive.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_play_continuity.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_subrw.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cdc_subrw_overrun.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cd_pacing_timer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cue_geometry.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cue_layout.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cue_subcode.py -v

.PHONY: check-config
check-config:
	$(PYTHON) -B -m unittest discover -s . -p 'test_config*.py' -v

.PHONY: check-native-cover
check-native-cover:
	$(PYTHON) -B -m unittest discover -s . -p 'test_covertool*.py' -v

.PHONY: check-cover-display
check-cover-display:
	$(PYTHON) -B -m unittest discover -s . -p test_cover_hash.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_cover_display.py -v

.PHONY: check-mcu-diskio
check-mcu-diskio:
	$(PYTHON) -B -m unittest discover -s . -p test_mcu_diskio.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_sd_reset_owner.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_sd_safety.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_sd_transfer.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_sd_media.py -v

.PHONY: check-fatfs
check-fatfs:
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_float.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_getcwd.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_mkdir_rollback.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_fsinfo.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fat32_app.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_expand.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_seek.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_directory.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_growth.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_upcase.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_boot_checksum.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fatfs_valid_data.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_unicode_ranges.py -v

.PHONY: check-menu-binary
check-menu-binary:
	$(PYTHON) -B -m unittest discover -s . -p test_menu_binary_bounds.py -v

check-firmware-save:
	$(PYTHON) -B -m unittest discover -s . -p test_menu_backup_checksum.py -v
	$(PYTHON) -B -m unittest discover -s . -p 'test_firmware_save*.py' -v
	$(PYTHON) -B -m unittest discover -s . -p test_save_ack.py -v

check-mcu-save:
	$(PYTHON) -B -m unittest discover -s . -p 'test_mcu_save*.py' -v

check-native-save:
	$(PYTHON) -B -m unittest discover -s . -p 'test_mems_*.py' -v
	$(PYTHON) -B -m unittest discover -s . -p 'test_savetool_*.py' -v

check-web-cover:
	$(PYTHON) -B -m unittest discover -s . -p test_web_cover.py -v

check-web-cover-browser:
	$(PYTHON) -B web_cover_fixtures.py build/web-cover-browser
	node web_cover_browser.cjs
	node web_cover_picker.cjs ../tools/covertool/web/index.html build/web-cover-browser build/web-cover-browser/picker-results.json
	node web_cover_render.cjs ../tools/covertool/web/index.html build/web-cover-render

check-web-cover-capacity:
	$(PYTHON) -B web_cover_fixtures.py --capacity build/web-cover-capacity
	node web_cover_capacity.cjs build/web-cover-capacity/full-unique.bin build/web-cover-app-capacity ../tools/covertool/web/index.html

check-save-endian:
	$(PYTHON) -B -m unittest discover -s . -p test_save_endian.py -v

check-web-save:
	$(PYTHON) -B -m unittest discover -s . -p 'test_web_save*.py' -v

check-web-save-browser:
	$(PYTHON) -B web_save_ui.py build/web-save-ui-tests
	node web_save_browser.cjs build/web-save-ui-tests ../tools/savetool/web/index.html
	node web_save_render.cjs ../tools/savetool/web/index.html build/web-save-ui-tests build/web-save-render

check-web-save-capacity:
	$(PYTHON) -B web_save_ui.py --capacity build/web-save-capacity
	node web_save_app_capacity.cjs build/web-save-capacity/full-saroo.bin build/web-save-app-capacity ../tools/savetool/web/index.html

check-web-save-append:
	node --test web_save_append.test.mjs

check-arabic:
	$(PYTHON) -B -m unittest discover -s . -p test_arabic.py -v

# Source-to-output admission for both direct and isolated menu builds.
check-menu-build-assets:
	CARGO_NET_OFFLINE=true $(PYTHON) -B -m unittest -v \
		test_font_coverage.FontCoverageTests.test_original_records_and_independent_additions \
		test_font_coverage.FontCoverageTests.test_romanian_comma_below_matches_source_and_renders \
		test_font_coverage.FontCoverageTests.test_reproducible_latin_font \
		test_font_coverage.FontCoverageTests.test_reproducible_original_converter \
		test_arabic.ArabicTests.test_generated_table_and_independent_oracle \
		test_arabic.ArabicTests.test_selected_font_rebuild_and_production_glyphs

check-menu-assets: check-host-tools

check-host-tools:
	cargo fmt --manifest-path ../tools/Cargo.toml --all --check
	cargo clippy --locked --manifest-path ../tools/Cargo.toml --workspace --all-targets -- -D warnings
	cargo test --locked --manifest-path ../tools/Cargo.toml --workspace
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_memory.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_cache.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_cache_read.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_cache_geometry.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_refresh_interval.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_refresh_window.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_sdram_capture.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_fmc_stream.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_abus_write.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_data_direction.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_clock_retention.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_fpga_cart_id.py -v

check-peripherals:
	$(PYTHON) -B -m unittest discover -s . -p test_menu_peripherals.py -v

check-font:
	$(PYTHON) -B -m unittest discover -s . -p test_font_coverage.py -v

check-language-catalog:
	$(PYTHON) -B -m unittest discover -s . -p test_language_catalog.py -v

check-menu-text:
	$(PYTHON) -B -m unittest discover -s . -p test_menu_text.py -v
	$(PYTHON) -B -m unittest discover -s . -p test_menu_utf8.py -v

check-language: $(BUILD_DIR)/language
	UBSAN_OPTIONS=halt_on_error=1 $(BUILD_DIR)/language

$(BUILD_DIR)/language: language.c ../Firm_Saturn/language.c ../Firm_Saturn/main.h
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) $(SANITIZERS) language.c -o $@

clean:
	rm -rf $(BUILD_DIR)

.PHONY: check-language-collision
check-language-collision:
	$(PYTHON) -B -m unittest discover -s . -p test_language_collision.py -v
