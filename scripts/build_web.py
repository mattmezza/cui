#!/usr/bin/env python3
"""Build the browser gallery with pinned Zig or the WASI SDK."""
from site_language import website_data
from icon_assets import embedded_names
from verify_developer_site import SHAPED_FONTS, SHAPED_ITALICS, SHAPED_MODULE
import argparse
import hashlib
import json
import html
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
SOURCES = ["src/theme/cui_skeleton_palette.c", "src/components/cui_skeleton_presentation.c", "src/core/cui_background.c", "src/base/cui_slider_model.c", "src/base/cui_base_slider_model.c", "src/theme/cui_slider_palette.c", "src/components/cui_slider_style.c", "src/components/cui_styled_slider_model.c", "src/base/cui_otp_events.c", "src/base/cui_number_events.c", "src/base/cui_numeric_selection_events.c", "src/base/cui_tabs_events.c", "src/components/cui_text_overflow.c", "web/modules/cui_shadow_bridge.c", "src/base/cui_button_group.c", 'examples/composed_apps/app.c', 'src/effects/cui_effects.c', 'src/base/cui_questionnaire_observer.c', 'src/base/cui_questionnaire_snapshots.c', 'src/base/cui_questionnaire.c', 'src/components/cui_questionnaire.c', 'src/components/cui_questionnaire_presentation.c', 'src/base/cui_speech.c', 'src/components/cui_speech.c',
           'src/base/cui_chart.c', 'src/components/cui_chart.c',
           'src/base/cui_text_view.c', 'src/components/cui_text_view.c',
           'src/base/cui_root.c', 'src/components/cui_root.c',
           'src/base/cui_command.c', 'src/components/cui_command.c',
           'src/base/cui_settings.c', 'src/components/cui_settings.c',
           'src/base/cui_carousel.c', 'src/components/cui_carousel.c',
           'src/base/cui_sidebar.c', 'src/components/cui_sidebar.c',
           'src/base/cui_textarea.c', 'src/components/cui_textarea.c',
           'src/base/cui_description.c', 'src/components/cui_description.c',
           'src/base/cui_chrome.c', 'src/components/cui_chrome.c',
           'src/base/cui_resizable.c', 'src/components/cui_resizable.c',
           'src/base/cui_icon.c', 'src/components/cui_icon.c',
           'src/base/cui_toolbar.c', 'src/components/cui_toolbar.c',
           'src/base/cui_video.c', 'src/components/cui_video_controls.c', 'src/components/cui_styled_slider_events.c',
           'src/base/cui_media.c', 'src/components/cui_media.c', 'src/base/cui_message.c', 'src/components/cui_message.c', 'src/core/cui.c', 'src/base/cui_base.c', 'src/base/cui_models.c',
           'src/base/cui_overlay.c', 'src/base/cui_virtual.c', 'src/base/cui_virtual_scroll.c', 'src/components/cui_virtual.c', 'src/base/cui_dock.c', 'src/components/cui_dock.c', 'src/base/cui_plot.c', 'src/components/cui_plot.c', 'src/components/cui_plot_motion.c', 'src/base/cui_edit.c', 'src/base/cui_editor.c', 'src/components/cui_editor.c',
           'src/base/cui_scroll.c', 'src/components/cui_scroll.c',
           'src/base/cui_status.c', 'src/components/cui_status.c',
           'src/base/cui_otp.c', 'src/components/cui_otp.c',
           'src/base/cui_form.c', 'src/components/cui_form.c',
           'src/base/cui_surface.c', 'src/components/cui_surface.c',
           'src/base/cui_dialog_composition.c', 'src/components/cui_dialog_composition.c',
           'src/base/cui_table.c', 'src/components/cui_table.c',
           'src/base/cui_tree.c', 'src/components/cui_tree.c',
           'src/base/cui_picker.c', 'src/components/cui_picker.c',
           'src/components/cui_picker_events.c',
           'src/base/cui_date_time_picker.c', 'src/components/cui_date_time_picker.c',
           'src/base/cui_time_text.c', 'src/base/cui_time_field_v1.c', 'src/components/cui_time_field_v1.c',
           'src/base/cui_date_picker_actions.c', 'src/components/cui_date_picker_actions.c',
           'src/base/cui_numeric.c', 'src/components/cui_numeric.c',
           'src/base/cui_content.c', 'src/components/cui_content.c',
           'src/base/cui_clipboard.c', 'src/components/cui_clipboard.c',
           'src/components/cui_hover_card_extended.c',
           'src/base/cui_kbd.c',
           'src/components/cui_kbd.c',
           'src/base/cui_stepper_navigation.c',
           'src/components/cui_stepper_navigation.c',
           'src/components/cui_stepper_visual.c',
           'src/components/cui_stepper_presentation.c',
           'src/base/cui_color_entry.c',
           'src/components/cui_color_entry.c',
           'src/base/cui_color_hsla.c', 'src/base/cui_color_hsla_entry.c',
           'src/components/cui_color_picker_popup.c',
           'src/base/cui_disclosure.c', 'src/components/cui_disclosure.c',
           'src/base/cui_choice.c', 'src/components/cui_choice.c',
           'src/base/cui_boolean_events.c',
           'src/base/cui_radio_group.c', 'src/components/cui_radio_group.c',
           'src/theme/cui_theme.c', 'src/theme/cui_theme_registry.c', 'src/theme/cui_theme_motion.c', 'src/components/cui_components.c', 'src/components/cui_label.c', 'web/gallery.c']
EXPORTS = ['gallery_badge_options', 'gallery_skeleton_options', 'gallery_slider_options', 'gallery_slider_stats', 'gallery_slider_part_bounds', 'gallery_slider_legacy_fixture', 'gallery_hover_policy', 'gallery_hover_preview', 'gallery_tooltip_preview', 'gallery_spinner_contract_options', 'gallery_spinner_contract', 'gallery_stepper_options', 'gallery_resizable_nested_options', 'gallery_tab_compare', 'gallery_dropdown_metadata_options', 'gallery_dropdown_style_options', 'gallery_popover_options', 'gallery_questionnaire_presentation_mode', 'gallery_questionnaire_progress_mode', 'gallery_avatar_options', 'gallery_avatar_metric', 'gallery_field_width', 'gallery_video_session', 'gallery_video_sync', 'gallery_video_buffer', 'gallery_video_commit', 'gallery_video_request_count', 'gallery_video_request', 'gallery_video_drain', 'gallery_video_overflow', 'gallery_spinner_options', 'gallery_regex_available', 'cui_canvas_inset_shadow_query', 'cui_canvas_inset_shadow_prepare', 'cui_canvas_inset_shadow_element_bound', 'gallery_shadow_value', 'cui_canvas_shadow_values', 'cui_canvas_shadow_query', 'cui_canvas_shadow_prepare', 'cui_canvas_shadow_width', 'cui_canvas_shadow_height', 'cui_canvas_shadow_bound', 'cui_canvas_shadow_layer_bound', 'cui_canvas_shadow_pixels', 'gallery_button_collection', 'gallery_button_collection_stat', 'gallery_button_focus', 'gallery_text_config', 'gallery_composition_bytes', 'gallery_owned_text', 'gallery_radio_stat', 'gallery_scrollbar_options', 'gallery_date_locale', 'gallery_date_display_pattern', 'gallery_calendar_today', 'gallery_date_value', 'gallery_touch_page_cancels', 'gallery_touch_page_available', 'gallery_touch', 'gallery_dock_panel_region', 'gallery_plot_mode', 'gallery_dock_stat', 'gallery_editor_stat', 'gallery_virtual_mode', 'gallery_virtual_window_stat', 'gallery_text_view_motion', 'gallery_text_view_motion_stat', 'gallery_typography_options', 'gallery_command_family', 'gallery_effects_options', 'gallery_effect_pixel', 'gallery_app_stat', 'gallery_pagination_options', 'gallery_rating_options', 'gallery_design_options', 'gallery_sheet_motion', 'gallery_screen_color', 'gallery_color_rgba', 'gallery_progress_mode', 'gallery_progress_shape', 'gallery_renderer_fixture', 'gallery_pointer_stats', 'gallery_font_metrics', 'gallery_keyboard_event', 'gallery_key_identity', 'gallery_key_character', 'gallery_key_stats', 'gallery_questionnaire_options', 'gallery_questionnaire_stats', 'gallery_speech_options', 'gallery_speech_stats', 'gallery_speech_text', 'gallery_chart_options', 'gallery_chart_content', 'gallery_chart_appearance', 'gallery_chart_stats', 'gallery_text_view_options', 'gallery_text_view_stats', 'gallery_root_stats', 'gallery_command_palette_options', 'gallery_command_palette_stats', 'gallery_settings_options', 'gallery_settings_stats', 'gallery_carousel_options', 'gallery_carousel_stats', 'gallery_theme_preset', 'gallery_theme_channel', 'gallery_sidebar_options', 'gallery_sidebar_stats', 'gallery_textarea_options', 'gallery_textarea_stats', 'gallery_textarea_text', 'gallery_title_options', 'gallery_title_action', 'gallery_toolbar_options', 'gallery_toolbar_activations', 'gallery_toolbar_cursor', 'gallery_description_options', 'gallery_status_options', 'gallery_chrome_typography', 'gallery_dock_title_mode', 'gallery_resizable_options', 'gallery_resizable_size', 'gallery_icon_options', 'gallery_icon_stats', 'gallery_cursor', 'gallery_control_cursor', 'gallery_control_options', 'gallery_control_stats', 'gallery_image_options', 'gallery_image_stats', 'gallery_attachment_options', 'gallery_attachment_stats', 'gallery_checkbox_state', 'gallery_message_options', 'gallery_message_actions', 'gallery_conversation', 'gallery_dropdown_options', 'gallery_tabs_options', 'gallery_tabs_scroll', 'gallery_shimmer_mode', 'gallery_shimmer_phase', 'gallery_init', 'gallery_error', 'gallery_scroll', 'gallery_scroll_pixels', 'gallery_table_pin', 'gallery_table_mode', 'gallery_table_selection_mode', 'gallery_table_appearance', 'gallery_disclosure_options', 'gallery_disclosure_progress', 'gallery_disclosure_actions', 'gallery_notification_options', 'gallery_notification_stats', 'gallery_notification_entry', 'gallery_tag_options', 'gallery_marker_options', 'gallery_otp_options', 'gallery_otp_completions', 'gallery_otp_cursor', 'gallery_next_wake', 'gallery_group_mode', 'gallery_group_actions', 'gallery_form_mode', 'gallery_form_typography', 'gallery_form_submissions', 'gallery_dialog_options', 'gallery_surface_variant', 'gallery_surface_open', 'gallery_alert_attempts', 'gallery_input_mode', 'gallery_input_selection', 'gallery_event', 'gallery_text', 'gallery_composition', 'gallery_ime_rect', 'gallery_focus', 'gallery_ordered_time_tab', 'gallery_ordered_time_leave', 'gallery_accessibility_activate', 'gallery_accessibility_focus', 'gallery_accessibility_set_value', 'gallery_frame', 'gallery_plot_wheel', 'gallery_plot_domain',
           'gallery_backgrounds_negotiate', 'gallery_draw_version', 'gallery_prepare_background',
           'gallery_background_raster_field', 'gallery_background_raster_pixels',
           'gallery_clipboard_request', 'gallery_clipboard_complete', 'gallery_clipboard_result', 'gallery_selection_mode', 'gallery_choice_typography', 'gallery_list_bounded', 'gallery_combobox_dialog', 'gallery_select_dialog', 'gallery_density', 'gallery_modal', 'gallery_keyboard_trapped', 'gallery_time', 'gallery_redraw', 'gallery_hover_state', 'gallery_count', 'gallery_command', 'gallery_command_text', 'gallery_command_length', 'gallery_bitmap_pixels', 'gallery_bitmap_revision', 'gallery_bitmap',
           'gallery_command_paragraph', 'gallery_command_paragraph_length', 'gallery_typography_bottom',
           'gallery_semantic_id', 'gallery_semantic_parent', 'gallery_semantic_controls', 'gallery_semantic_labelled_by',
           'gallery_semantic_active_option', 'gallery_combobox_query_selection', 'gallery_text_value', 'gallery_readonly_text_value', 'gallery_owned_selection', 'gallery_owned_replace', 'gallery_owned_clipboard',
           'gallery_semantic_count', 'gallery_semantic', 'gallery_semantic_name', 'gallery_semantic_description', 'gallery_semantic_description_length', 'gallery_semantic_text_value', 'gallery_semantic_text_value_length',
           'gallery_semantic_length', 'gallery_date_typography', 'gallery_notice_typography', 'gallery_clicks', 'malloc', 'free']

def public_version(header):
    """Read exactly one public string version; never substitute the CMake ABI version."""
    values = re.findall(r'^\s*#\s*define\s+CUI_VERSION\s+"([^"\n]+)"\s*$', header, re.MULTILINE)
    definitions = re.findall(r'^\s*#\s*define\s+CUI_VERSION\b', header, re.MULTILINE)
    if len(values) != 1 or len(definitions) != 1:
        raise ValueError('Expected exactly one public CUI_VERSION string definition')
    return values[0]

def versioned_index(template, header):
    if template.count('__CUI_VERSION__') != 1:
        raise ValueError('Expected one web version placeholder')
    return template.replace('__CUI_VERSION__', html.escape(public_version(header), quote=True))

SHAPED_EXPORTS = ['gallery_install_fonts', 'gallery_font_weights', 'gallery_typography_tracking',
                  'gallery_prepare_shaped_text', 'gallery_shaped_text_field',
                  'gallery_shaped_text_pixels', 'gallery_shaped_text_key',
                  'gallery_shaped_text_key_data']

GALLERY_DATA = ('catalog.json', 'docs.json', 'themes.json', 'api-index.json', 'icons.json')


def write_gallery_bundle(out, index, javascript, extra_assets=()):
    """Publish one immutable URL prefix for a self-contained gallery runtime."""
    (out / 'gallery.js').write_text(javascript, encoding='utf-8', newline='\n')
    modules = [path.relative_to(out).as_posix() for path in sorted((out / 'modules').rglob('*.js'))]
    fonts = ['assets/fonts/geist.woff2', 'assets/fonts/geist-mono.woff2',
             'assets/fonts/noto-sans-variable.woff2']
    names = ['gallery.css', 'gallery.js', 'secure_input.js', 'gallery.wasm',
             *modules, *fonts, *extra_assets, *GALLERY_DATA]
    hashes = {name: hashlib.sha256((out / name).read_bytes()).hexdigest() for name in names}
    fingerprint = hashlib.sha256(json.dumps(hashes, sort_keys=True).encode('utf-8')).hexdigest()
    prefix = f'gallery-assets/{fingerprint[:16]}/'
    for name in names:
        destination = out / prefix / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(out / name, destination)
    for name in ('gallery.css', 'gallery.js', 'api-index.json', *fonts):
        index = index.replace(f'"./{name}"', f'"./{prefix}{name}"')
    (out / 'index.html').write_text(index, encoding='utf-8', newline='\n')
    return prefix, hashes

def build_shaped_gallery(out, sdk, font_directory, regex_library, module_name):
    fonts = []
    for name in sorted(SHAPED_FONTS | SHAPED_ITALICS):
        source = font_directory / Path(name).name.removeprefix('shaped-')
        if name in SHAPED_FONTS or source.exists():
            fonts.append((source, name))
    for font, _ in fonts:
        if not font.is_file() or not 0 < font.stat().st_size <= 4 * 1024 * 1024:
            raise ValueError(f'Expected an explicit font file of at most 4 MiB: {font}')
    font_notices = (font_directory / 'LICENSE.txt').read_text(encoding='utf-8').strip()
    if not font_notices:
        raise ValueError('Supply the font licenses and notices in --shaped-fonts/LICENSE.txt')
    version = (sdk / 'VERSION').read_text(encoding='utf-8').splitlines()
    if not version or version[0] != '34.0':
        raise ValueError('The shaped gallery requires WASI SDK 34.0')
    toolchain = (sdk / 'share/cmake/wasi-sdk-p1.cmake').resolve(strict=True)
    build = ROOT / 'build/gallery-shaped-wasm'
    subprocess.run(['cmake', '-S', str(ROOT / 'web/shaped_gallery'), '-B', str(build), '-G', 'Ninja',
                    f'-DCMAKE_TOOLCHAIN_FILE={toolchain}', '-DCMAKE_BUILD_TYPE=MinSizeRel',
                    '-DCUI_GALLERY_SOURCES=' + ';'.join(SOURCES),
                    '-DCUI_GALLERY_EXPORTS=' + ';'.join(EXPORTS + SHAPED_EXPORTS),
                    f'-DCUI_GALLERY_REGEX_LIBRARY:FILEPATH={regex_library or ""}'], check=True)
    environment = os.environ.copy()
    environment.setdefault('CMAKE_BUILD_PARALLEL_LEVEL', '2')
    subprocess.run(['cmake', '--build', str(build), '--target', 'gallery'], env=environment, check=True)
    shutil.copyfile(build / 'gallery.wasm', out / module_name)
    for source, name in fonts:
        destination = out / name
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, destination)
    notices = [(name, (build / 'licenses' / f'{name}.txt').read_text(encoding='utf-8'))
               for name in ('FreeType', 'HarfBuzz', 'SheenBidi')]
    notices[0] = ('FreeType', 'This software is based in part on the work of the FreeType Team.\n\n'
                  + notices[0][1])
    notices.append(('Shaped gallery fonts', font_notices))
    licenses = ''.join(f'\n\n{name}\n{"=" * len(name)}\n{license_text}\n' for name, license_text in notices)
    return licenses, [name for _, name in fonts]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--output', type=Path, default=ROOT / 'build/web')
    p.add_argument('--zig', default='zig')
    p.add_argument('--regex-library', type=Path, help='Optional compiled wasm32-wasip1 libcui_regex.a; default needs no Rust/archive')
    p.add_argument('--shaped-fonts', type=Path, help='Opt in with regular.ttf, mono.ttf, arabic.ttf and LICENSE.txt. Add italic.ttf or mono-italic.ttf for italic faces.')
    p.add_argument('--wasi-sdk', type=Path, help='Unpacked WASI SDK 34 for the shaped-font profile')
    p.add_argument('--optional-shaped-text', action='store_true',
                   help='Build both renderers and keep Canvas as the default')
    args = p.parse_args()
    if bool(args.shaped_fonts) != bool(args.wasi_sdk):
        p.error('--shaped-fonts and --wasi-sdk must be provided together')
    if args.optional_shaped_text and not args.shaped_fonts:
        p.error('--optional-shaped-text requires --shaped-fonts and --wasi-sdk')
    regex_library = args.regex_library.resolve() if args.regex_library else None
    if regex_library and not regex_library.is_file():
        p.error('--regex-library must point to a compiled wasm32-wasip1 archive')
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    shaping_notices = ''
    shaped_assets = []
    version = None
    if not args.shaped_fonts or args.optional_shaped_text:
        version = subprocess.check_output([args.zig, 'version'], text=True).strip()
        if version != '0.16.0':
            raise RuntimeError(f'Expected Zig 0.16.0, found {version}')
        regex_link = ['-DCUI_GALLERY_REGEX=1', str(regex_library)] if regex_library else []
        subprocess.run([args.zig, 'cc', '-target', 'wasm32-wasi', '-mexec-model=reactor',
            '-std=c11', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
            '-I', str(ROOT / 'include'), '-I', str(ROOT / 'third_party/clay'),
            *[str(ROOT / s) for s in SOURCES], *regex_link, '-lm', '-Wl,-z,stack-size=8388608',
            *[f'-Wl,--export={s}' for s in EXPORTS], '-o', str(out / 'gallery.wasm')], check=True)
    if args.shaped_fonts:
        module_name = SHAPED_MODULE if args.optional_shaped_text else 'gallery.wasm'
        shaping_notices, shaped_assets = build_shaped_gallery(
            out, args.wasi_sdk, args.shaped_fonts, regex_library, module_name)
        if args.optional_shaped_text:
            shaped_assets.append(module_name)
    shutil.copytree(ROOT / 'web/modules', out / 'modules', dirs_exist_ok=True)
    shutil.copytree(ROOT / 'web/assets', out / 'assets', dirs_exist_ok=True)
    for name in ['gallery.css', 'secure_input.js']:
        shutil.copyfile(ROOT / 'web' / name, out / name)
    shutil.copyfile(ROOT / 'examples/skeleton_recipes/scene.h', out / 'skeleton_recipes_example.h')
    index = (ROOT / 'web/index.html').read_text(encoding='utf-8')
    index = versioned_index(index, (ROOT / 'include/cui/cui.h').read_text(encoding='utf-8'))
    javascript = (ROOT / 'web/gallery.js').read_text(encoding='utf-8')
    javascript = javascript.replace("'__CUI_SHAPED_ITALIC_ASSETS__'",
                                    json.dumps(sorted(SHAPED_ITALICS.intersection(shaped_assets))))
    javascript = javascript.replace("'__CUI_GALLERY_OPTIONAL_SHAPED__'",
                                    json.dumps(args.optional_shaped_text))
    attachment_example = (ROOT / 'web/attachment_slots_example.h').read_text(encoding='utf-8')
    javascript = javascript.replace("'__CUI_ATTACHMENT_SLOTS__'", json.dumps(attachment_example))
    badge_example = (ROOT / 'examples/badge_recipes/inbox.h').read_text(encoding='utf-8')
    javascript = javascript.replace("'__CUI_BADGE_INBOX__'", json.dumps(badge_example))
    plot_example = (ROOT / 'examples/plot_recipes/weekly_deployments.h').read_text(encoding='utf-8')
    javascript = javascript.replace("'__CUI_PLOT_WEEKLY_DEPLOYMENTS__'", json.dumps(plot_example))
    chart_guide = (ROOT / 'docs/CHART.md').read_text(encoding='utf-8')
    legend_example = re.search(r'<!-- chart-legend-example-begin -->\n```c\n(.*?)\n```\n'
                               r'<!-- chart-legend-example-end -->', chart_guide, re.S)
    if not legend_example:
        raise SystemExit('Missing the Chart series legend example in docs/CHART.md')
    javascript = javascript.replace("'__CUI_CHART_SERIES_LEGEND__'", json.dumps(legend_example[1]))
    command_guide = (ROOT / 'docs/COMMAND.md').read_text(encoding='utf-8')
    for marker, placeholder in [('command-panes-example', '__CUI_COMMAND_PANES__'),
                                ('command-owner-example', '__CUI_COMMAND_OWNER__'),
                                ('command-typography-example', '__CUI_COMMAND_TEXT_ROLES__'),
                                ('command-surface-example', '__CUI_COMMAND_SURFACE__')]:
        example = re.search(rf'<!-- {marker}-begin -->\n```c\n(.*?)\n```\n'
                            rf'<!-- {marker}-end -->', command_guide, re.S)
        if not example:
            raise SystemExit(f'Missing {marker} in docs/COMMAND.md')
        javascript = javascript.replace(f"'{placeholder}'", json.dumps(example[1]))
    forms = (ROOT / 'docs/FORMS.md').read_text(encoding='utf-8')
    group_example = re.search(r'<!-- input-group-typography-example-begin -->\n```c\n(.*?)\n```\n'
                              r'<!-- input-group-typography-example-end -->', forms, re.S)
    if not group_example:
        raise SystemExit('Missing the Input Group typography example in docs/FORMS.md')
    javascript = javascript.replace("'__CUI_INPUT_GROUP_TYPOGRAPHY__'", json.dumps(group_example[1]))
    for guide, marker, placeholder in [
        ('CHOICE', 'tabs-typography-example', '__CUI_TABS_TYPOGRAPHY__'),
        ('SIDEBAR', 'sidebar-typography-example', '__CUI_SIDEBAR_TYPOGRAPHY__'),
        ('TOOLBAR', 'toolbar-typography-example', '__CUI_TOOLBAR_TYPOGRAPHY__'),
        ('TEXT_VIEW', 'text-view-reading-pane', '__CUI_TEXT_VIEW_READING_PANE__'),
        ('MESSAGE', 'message-typography-example', '__CUI_MESSAGE_TYPOGRAPHY__'),
    ]:
        guide_text = (ROOT / 'docs' / f'{guide}.md').read_text(encoding='utf-8')
        example = re.search(rf'<!-- {marker}-begin -->\n```c\n(.*?)\n```\n'
                            rf'<!-- {marker}-end -->', guide_text, re.S)
        if not example:
            raise SystemExit(f'Missing {marker} in docs/{guide}.md')
        javascript = javascript.replace(f"'{placeholder}'", json.dumps(example[1]))
    settings_example = (ROOT / 'examples/settings_recipes/alert_description.h').read_text(encoding='utf-8')
    javascript = javascript.replace("'__CUI_SETTINGS_ALERT_DESCRIPTION__'", json.dumps(settings_example))
    model = (ROOT / 'examples/settings_recipes/workspace_pages.h').read_text(encoding='utf-8')
    example = (ROOT / 'examples/settings_recipes/virtual_groups.c').read_text(encoding='utf-8')
    settings_workspaces = model + '\n' + example.split('#include "workspace_pages.h"\n', 1)[1]
    javascript = javascript.replace("'__CUI_SETTINGS_WORKSPACE_EXAMPLE__'", json.dumps(settings_workspaces))
    shutil.copyfile(ROOT / 'third_party/gpui_themes/presets.json', out / 'themes.json')
    profile = 'web-default-icons'
    if args.shaped_fonts:
        profile += '-optional-shaped' if args.optional_shaped_text else '-shaped'
    if regex_library:
        profile += '-regex'
    subprocess.run(['uv', 'run', str(ROOT / 'scripts/build_docs.py'), '--output', str(out),
                    '--profile', profile], check=True)
    icon_archive = json.loads((ROOT / 'third_party/gpui_icons/icons.json').read_text())
    defaults = embedded_names(icon_archive)
    icons = [{'name': name, 'embedded': name in defaults} for name in sorted(icon_archive['icons'])]
    (out / 'icons.json').write_text(json.dumps({'source_commit': icon_archive['source_commit'],
        'icons': icons}, indent=2) + '\n')
    manifest = website_data(json.loads((ROOT / 'docs/gpui-parity.json').read_text(encoding='utf-8')))
    usage = json.loads((ROOT / 'docs/component-usage.json').read_text(encoding='utf-8'))['components']
    if [c['name'] for c in usage] != [c['name'] for c in manifest['components']]:
        raise ValueError('Component usage must match all 78 manifest families')
    for component, explanation in zip(manifest['components'], usage):
        component['usage'] = explanation
    extension_revision = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    manifest['extensions'] = [
        {'name': 'Video', 'category': 'extensions', 'status': 'extension',
         'public_header': 'include/cui/cui_video.h', 'source_commit': extension_revision,
         'features': [{'name': 'Browser-decoded base video surface', 'status': 'tested'}],
         'limitations': ['Extension outside the frozen baseline.', 'Decoding, playback, audio and source ownership are host services.'],
         'usage': {'composition': 'cui_video_surface with host-controlled playback',
             'state_ownership': 'Host retains timeline and decoded RGBA pixels through rendering.',
             'interaction': 'This surface has no built-in playback controls; the sample host autoplays muted video.',
             'usage': 'Use VideoPlayer for ready-to-use playback controls.',
             'docs': ['docs/VIDEO_GUIDE.md', 'docs/VIDEO_PLAYER.md']}},
        {'name': 'VideoPlayer', 'category': 'extensions', 'status': 'extension',
         'public_header': 'include/cui/cui_video_controls.h', 'source_commit': extension_revision,
         'features': [{'name': 'Reusable player with standard CUI controls and player-only fullscreen', 'status': 'tested'},
                      {'name': 'Optional mute and volume with host confirmation', 'status': 'tested'}],
         'limitations': ['Extension outside the frozen baseline.',
             'Browser sample includes sound; codec and fullscreen support vary. Safari is not validated.',
             'Native audio requires an optional host adapter. Subtitles and foreign binding player facades are unavailable.'],
         'usage': {'composition': 'cui_video_player_defaults plus cui_video_player_with_audio or cui_video_player',
             'state_ownership': 'Browser host owns media, timeline confirmation and bounded RGBA staging storage.',
             'interaction': 'Typed requests are drained after rendering; confirmed decoder state is synchronized back.',
             'usage': 'Play, scrub, skip two seconds, mute, adjust volume, change rate and fullscreen only the player.',
             'docs': ['docs/VIDEO_PLAYER.md', 'docs/VIDEO_GUIDE.md']}}
    ]
    (out / 'catalog.json').write_text(json.dumps(manifest, indent=2)+'\n')
    prefix, gallery_assets = write_gallery_bundle(out, index, javascript, shaped_assets)
    notices = (ROOT / 'LICENSE').read_text(encoding='utf-8') + '\n\nClay layout engine\n==================\n' + (ROOT / 'third_party/clay/LICENSE').read_text(encoding='utf-8') + '\n\nNanoSVG\n=======\n' + (ROOT / 'third_party/nanosvg/LICENSE').read_text(encoding='utf-8') + '\n\nGPUI Kit icons\n==============\n' + (ROOT / 'third_party/gpui_icons/LICENSE').read_text(encoding='utf-8') + '\n\n' + (ROOT / 'web/TOOLCHAIN_NOTICES.txt').read_text(encoding='utf-8')
    notices += '\n\nGPUI Kit theme presets\n======================\n' + (ROOT / 'third_party/gpui_themes/LICENSE').read_text(encoding='utf-8')
    notices += '\n\nUnicode 17 data\n===============\n' + (ROOT / 'third_party/unicode/17.0.0/LICENSE.txt').read_text(encoding='utf-8')
    notices += '\n\nGeist Sans and Geist Mono 1.9.2\n=============================\n' + (ROOT / 'web/assets/fonts/OFL.txt').read_text(encoding='utf-8')
    notices += '\n\nNoto Sans from Fontsource 5.3.0\n==============================\n' + (ROOT / 'web/assets/fonts/OFL-NotoSans.txt').read_text(encoding='utf-8')
    if regex_library:
        notices += '\n\nOptional regex provider and Rust runtime\n========================================\n'
        for notice in sorted((ROOT / 'backends/regex/licenses').iterdir()):
            notices += f'\n{notice.name}\n{"-" * len(notice.name)}\n' + notice.read_text(encoding='utf-8')
    (out / 'LICENSE.txt').write_text(notices + shaping_notices, encoding='utf-8')
    downloads = out / 'downloads'
    downloads.mkdir(exist_ok=True)
    archive = downloads / 'cui-native.tar.gz'
    subprocess.run([sys.executable, str(ROOT / 'scripts/native_bundle.py'), '--output', str(archive)], check=True)
    checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
    (downloads / 'cui-native.tar.gz.sha256').write_text(checksum + '  cui-native.tar.gz\n')
    info = json.loads((out / 'build-info.json').read_text())
    info['build_options'] = {'CUI_ICON_ALL_ASSETS': False, 'CUI_GALLERY_REGEX': bool(regex_library),
                             'target': 'wasm32-wasi', 'zig': version}
    if args.optional_shaped_text:
        info['build_options'].update(CUI_GALLERY_SHAPED_TEXT_OPTIONAL=True, wasi_sdk='34.0')
    elif args.shaped_fonts:
        info['build_options'].update(CUI_GALLERY_SHAPED_TEXT=True, wasi_sdk='34.0')
        del info['build_options']['zig']
    info['gallery_assets_sha256'] = {prefix + name: digest for name, digest in gallery_assets.items()}
    info['shell_assets_sha256'] = {prefix + name: gallery_assets[name] for name in ('gallery.css', 'gallery.js')}
    info['gallery_wasm_sha256'] = gallery_assets['gallery.wasm']
    info['gallery_data_sha256'] = {prefix + name: gallery_assets[name] for name in GALLERY_DATA}
    info['downloads'] = {'downloads/cui-native.tar.gz': {'sha256': checksum, 'bytes': archive.stat().st_size}}
    (out / 'build-info.json').write_text(json.dumps(info, indent=2) + '\n')
    subprocess.run([sys.executable, str(ROOT / 'scripts/build_sharing.py'), '--output', str(out)], check=True)
    (out / '.nojekyll').touch()
    print(f'Gallery built at {out}; serve over HTTP, e.g. python -m http.server -d {out}')

if __name__ == '__main__':
    main()
