/* SPDX-License-Identifier: GPL-3.0-or-later */
/* wasm_api.h — C ABI exposed to the web page by the WebAssembly build.
 *
 * All strings returned are NUL-terminated and live in the module's linear
 * memory. The input path is a fixed internal buffer (no malloc needed): the
 * page writes bytes at elz_wasm_input_ptr() then calls elz_wasm_respond(len).
 * See docs/08-webassembly.md.
 */
#ifndef ELZ_WASM_API_H
#define ELZ_WASM_API_H

/* "ELIZA 6617 <version>". */
const char *elz_wasm_version(void);

/* The full embedded DOCTOR script text (NUL-terminated). */
const char *elz_wasm_doctor_script(void);

/* The opening line shown when a session starts. */
const char *elz_wasm_greeting(void);

/* Pointer to / capacity of the fixed input buffer in linear memory. */
char *elz_wasm_input_ptr(void);
int elz_wasm_input_cap(void);

/* Process `len` bytes currently in the input buffer and return the reply. */
const char *elz_wasm_respond(int len);

/* Restart the conversation (clear round-robin cursors and the memory queue). */
void elz_wasm_reset(void);

/* Script switching (the browser has no filesystem, so scripts are embedded).
 * Each script has a stable version name (shared by all language variants) and a
 * 2-letter language code, so the page can show the version as a menu and the
 * language as a toggle. */
int elz_wasm_script_count(void);
const char *elz_wasm_script_name(int id);
const char *elz_wasm_script_lang(int id);
/* Switch the active script; returns tagged lines to render (clear + greeting). */
const char *elz_wasm_select_script(int id);

/* The initial screen, as tagged lines (see below). */
const char *elz_wasm_startup(void);

/* Handle one submitted line (a slash-command or a sentence) and return the
 * lines to display. The result is a tiny tagged protocol: each line is either
 * "<tag>\t<text>" (tag is one of eliza/sys/err) or the bare directive "clear".
 * This keeps *all* application logic in C; the browser JS is only a renderer. */
const char *elz_wasm_submit(int len);

#ifndef __wasm__
/* Native-only: release the lazily-created script/session (used by tests so
 * they leave no leaks; not exported to the browser). */
void elz_wasm_internal_teardown(void);
#endif

#endif /* ELZ_WASM_API_H */
