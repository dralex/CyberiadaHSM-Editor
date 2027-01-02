# The Testing System

The editor is tested as a black box: the full application — window, scene and
model wired exactly as shipped — runs under the Qt offscreen platform and is
driven through the batch mode instead of the GUI event loop. Test verdicts come
from exit codes, canonical stdout dumps and produced files compared against
good references.

The behaviour under test is written down in `docs/EDITOR-SPEC.md` — the root
specification of the editor's required behaviour, its requirements identified
`EDIT-<AREA>-<n>`. Every layer here checks those requirements; a verdict traces
to the requirement it holds.

## Architecture

```
  run-tests.sh  /  ctest
    |   per test: diagram .graphml [+ command script] + good files
    v
  CyberiadaPro --batch <file>   (QT_QPA_PLATFORM=offscreen)
  +------------------------------------------------------+
  | full application: window + tab line + documents      |
  | batch driver instead of app.exec():                  |
  |   open <file>      -> model + scene loading          |
  |   dump             -> canonical text on stdout  (L1) |
  |   edit <op> ...    -> model/scene mutators      (L2) |
  |   open/switch/close -> the tab line       (tabs)     |
  |   save / export    -> document / image files    (L2+)|
  |   errors           -> stderr + exit code, no dialogs |
  +------------------------------------------------------+
        |                |                 |
   stdout dump      saved .graphml     exported image
   vs *-output.txt  vs *-output.graphml   vs good image
                    (or cybparser diff)   (with tolerance)
```

### Undo/redo

```
  gesture (scene press ... release)     single-shot edit (dialog, property, script)
          |                                        |
   beginUndoStep()  ... N mutations ...  endUndoStep()   (a mutator opens its own
          |                                                step when none is open)
          v
   first mutation of a step: encode the document "before"; on the step end:
   encode "after"; push DocumentStep{before, after} if they differ
          |
   undo/redo: decode the snapshot into the document -> model reset -> the
   scene rebuilds its items (view kept, selection restored by id), the
   properties widget clears, the tree is re-rooted; the clean state of the
   stack marks the window title and drives the save prompt
```

The snapshot is the Cyberiada 1.0 encoding in memory; a restored document
keeps its file identity, so the `file:`/`format:` fields of the dump do not
move across an undo. The undo tier proves the fidelity end to end: the
`undo-all` script edits the hierarchy diagram with the `add-elements`
commands and undoes them all - the dump must equal the untouched L1 good
file; `redo-all` redoes them all and must equal the `add-elements` L2 dump
and saved document. Neither case owns a reference file.

## Test layers

Each layer checks a class of `EDITOR-SPEC` requirements. The layers below are the
mechanism; the matrix after them maps each specification area to the layers that hold it.

| Layer | What is checked                                                | Status      |
|-------|----------------------------------------------------------------|-------------|
| L0    | smoke: every diagram opens offscreen, the process exits clean  | implemented |
| L1    | load/dump: canonical model + scene dumps vs good text        | implemented |
| L2    | editing: scripted mutations, then dump/save vs good files         | implemented |
| L3    | render: offscreen image export vs good images with tolerance | implemented |
| L4    | in-process: model contract and scene structure (QtTest)        | implemented |
| text  | text metrics: font and layout of every text item vs good text | implemented |
| reconstruct | reconstruction: the rebuilt geometry, shown and saved, vs good files | implemented |
| undo  | undo/redo: a script edits and undoes, the dump vs the existing good files | implemented |
| plugin | plugins: the batch plugin stage runs the example plugins of `tests/plugins/` through the test helper; the plugin sections, the dumps and the saved documents vs good files | implemented |
| polygon-unit | the unit tests of the test polygon package (`tests/polygon/`, see `POLYGON.md`); opt-in with `-DPOLYGON_TESTS=ON`; the tests of the tester's harness skip unless `Python3_EXECUTABLE` has the cybersphere agents framework | implemented |
| polygon-<id> | one case per open problem of the polygon register, green while it reproduces; opt-in with `-DPOLYGON_TESTS=ON` | implemented |

Which layer checks which `EDITOR-SPEC` area (the check kind is the requirement's, see the
specification §2):

| Area (`EDITOR-SPEC` §4) | Check kind | ctest layers                     |
|-------------------------|------------|----------------------------------|
| ROBUST                  | [C]        | L0, L2, undo                     |
| STRUCT                  | [U]        | L1, L4                           |
| SEM                     | [U]        | L4                               |
| NODE                    | [U]/[A]    | L1, L3, reconstruct              |
| EDGE                    | [U]/[A]    | L2, L3, reconstruct              |
| TEXT                    | [U]/[A]    | text, L3                         |
| TOOL                    | [A]        | L2, L4                           |
| HIST                    | [I]        | undo                             |
| IO                      | [I]/[C]    | L1, reconstruct, L2 save/reject  |
| META                    | [U]/[A]/[I]| L1, L2                           |
| INSPECT                 | [C]/[A]/[I]| inspect-reject, inspect-render   |
| DOC                     | [A]        | tabs, disk, L4                   |
| PLUG                    | [A]/[U]/[I]/[C] | plugin, L4                  |
| MODE                    | [A]        | mode (planned), L4 (planned)     |
| MD                      | [A]        | md (planned), L4 (planned)       |
| GIT                     | [A]        | git, L4                          |
| INDENT                  | [A]        | mode-indent, L4                  |
| PROJ                    | [A]        | elements, L4                     |
| DATA                    | [A]        | data, record, check-data, L4     |

The exploratory polygon runs the same requirements as standing laws over long histories;
`POLYGON.md` maps the check kinds to its oracles.

### Requirement coverage

Representative cases per `EDITOR-SPEC` area (not exhaustive; a case may cite the requirement
it checks in a comment):

| Area   | Cases (examples) |
|--------|------------------|
| ROBUST | `l0-*` smoke, `l4 test_crash_marker`, `test_batch_action_guard`, `test_edit_action_gating`, the `inspect-reject-*` cases |
| STRUCT | `l1-*` / `l4 test_item_hierarchy`, `test_load_scene`; names `test_name_edit`, `test_default_name_unique`, `test_name_only_state`; delete `l2 delete` + `test_delete`; subjects `l2 subjects`, `transition-subjects`, `test_move_subjects`, a link gone with its target `l4-links test_link_gone_with_target` (`EDIT-STRUCT-9`); a fragment in one field `l4-model test_fragment_one_field` (`EDIT-STRUCT-12`), a lost fragment made an element subject `test_fragment_reconcile` (`EDIT-STRUCT-13`); not-drawn SM tree mark `l4-model test_sm_not_drawn_mark` (`EDIT-STRUCT-11`); same-machine transition on retarget `l4-model test_retarget_refuses_cross_machine`, a cross-machine reparent dropping the stranded edges `l4-model test_reparent_across_machines_reconciles_transitions` (`EDIT-STRUCT-4`); clear-border content+origin `l4-scene test_clear_border_holds_content` (`EDIT-STRUCT-5`) |
| SEM    | `test_choice_edge_rule`, `test_choice_tip_attach`; endpoint kinds via the transition cases; submachine point rename `test_submachine_point_rename_guarded` (SEM-7/SEM-8: a submachine state's point keeps a non-empty name of the referenced machine) |
| NODE   | grow `test_move_grows_parent`, `test_nested_state_grows_parent`, `test_grow_cascades_to_ancestors`, `test_grow_skips_rectless_sm`; resize `test_border_resize`, `test_directional_grow`, `test_container_resize_clamp`, `test_comment_border_resize`, `test_resize_holds_children` (NODE-5: a resize holds every child — state, choice, comment — in place), `test_grow_holds_rect_children` (NODE-5/ROBUST-1: a grow counts the same rect children it holds and never fabricates a rect for a geometry-less child — no crash); place `test_new_element_place`; comment name `test_comment_name`; blocks `test_action_layout`; frame `reconstruct-sm-*`; same-parent move re-contains `test_move_within_parent_maintains_containment` (NODE-2: a drag/snapped move grows the parent, no relocation of the dragged child); new submachine state clears siblings `test_new_submachine_state_clears_siblings` (NODE-6); a drop pushes the overlapped siblings out the shorter way, the dropped state staying `test_drop_pushes_siblings`, `l2 drop-push` (NODE-6, the drag and the `move` verb); a composite without a rect draws its children off its centre `text-hierarchy`, `l3-choice` (NODE-15); text fit `test_simple_state_fits_text` (NODE-16: a simple state grows down to hold a new text, its edge ends keep their places) |
| EDGE   | attach `test_auto_attach`, `test_ctrl_snap_endpoint`, `test_choice_tip_attach`; points `l2 edge-points`, `test_point_edit`, `test_loop_polyline`, `test_double_click_removes_vertex`; self-loops outside the state (`EDIT-EDGE-22`) `test_loop_bare_default`, the side slots `test_loop_slots`, the shown route stored by a bend drag `test_loop_materialise`, the bends held outside on a resize `test_loop_resize_bends` + `l2 rename-move`, the label outside `test_loop_label_outside`, the side of the draw press `test_loop_draw_side` + `l2 gestures`, and the polygon `law:EDGE-22`; rebind `test_retarget_id`, `test_box_transition`; label `test_label_move`, `test_label_drag_tracks`, `label-geometry-*`, `test_label_shrinks_on_edit` (`EDIT-EDGE-13`: an edit re-fits the box width); endpoints held on a source/target resize `test_resize_holds_source_points`, held on a model-driven resize (the `move` verb) `test_model_resize_holds_endpoints` + `l2 rename-move`, and the always-on `law:EDGE-1` of the polygon with the `transition-stress` drill (`EDIT-EDGE-1`); an endpoint on a rounded corner kept by a reload `l4-model test_recover_keeps_corner_endpoint` (`EDIT-EDGE-1/15`); a self-loop source endpoint dragged onto the node centre held on the border, not flung to the origin `l2 loop-endpoint-centre` (`EDIT-EDGE-1`, polygon P-20/P-21); a comment subject link surviving an undo rebuild and a transition redraw without a freed item left for the paint `l2 loop-redraw-audit` (the orphan audit walks and paints every item, polygon P-22); snap (`EDIT-EDGE-15/16`) `l2 snap-transition`, `test_snap_border_rule`, `test_snap_endpoint_{drag,corner,exempt,ctrl,release}`, `test_snap_vertex_{small_steps,insert}`, `test_snap_loop_seed`, `test_snap_label_free`, `test_snap_roundtrip`; comment links (`EDIT-EDGE-6/17/19`) `l4-links test_link_drawn`, `test_link_follows_move`, `test_link_rebuilt`, `test_link_not_drawn_without_geometry`, the `Subject Link` lines of the `comment-transition` scene dumps, `l3-comment-transition`; the stored ends `l2 subject-verbs`, `subject-reconstruct` (`EDIT-EDGE-18`); the ends held on a resize `l4-links test_link_rebased_on_resize`, held on a model-driven resize `l4-links test_link_rebased_on_model_resize` (`EDIT-EDGE-19`, same `reattachCommentLinks` model path as `EDGE-1`); a cleared link leaving its ends before its comment is freed `l4-links test_cleared_link_detached`; a link to a choice ending anywhere on its rhombus border, drawn, dragged, stored and resized `l4-links test_link_to_choice`, filled by the update `l2 subject-choice` (`EDIT-EDGE-4/17`; the transition tips stay `test_choice_tip_attach`); the link handles, the retarget and the delete `l4-links test_link_handles_shown`, `test_link_selects_comment`, `test_link_retarget_by_handle`, `test_link_delete`, `l2 subject-handles`, `subject-delete`, the subject rows `l4-properties test_subject_edit` (`EDIT-EDGE-20`); the fragment underline `l4-links test_fragment_underlined`, `test_fragment_wrapped`, its fallback to the border `test_fragment_fallback`, the conversion drawn `test_fragment_reconciled`, the `underline` lines of `l2 subject-fragment` (a `--text` case) (`EDIT-EDGE-21`) |
| TEXT   | `test_action_edit`, `test_action_multiline`, `test_reset_discards_edit` (`EDIT-TEXT-13`), `test_double_click_action`, `test_double_click_label`, `l2 text-edit`, `l2 double-click` (the batch double click as the GUI sends it: each edits the title under it), `transition-notation`, the `text` metrics layer, `l4-highlight` (`EDIT-TEXT-7/8/11`), `l4-markdown test_comment_rendered`, `l2-render-markdown`, `l2-render-markdown-reject` (`EDIT-TEXT-14`), `l4-language` (`EDIT-TEXT-9/12`), `l4-properties test_multiline_dialog`/`test_multiline_edit`/`test_meta_description_multiline` (`EDIT-TEXT-10`) |
| TOOL   | `l4-window test_zoom_toolbar` (`EDIT-TOOL-7`: the Zoom toolbar on the screen in a diagram and in an architecture), `test_creation_tools`, `test_creation_tools_arm`, `test_new_{state,choice,comment,sm}_place`, empty-canvas centring `l4-scene test_new_state_empty_canvas_centres` (`EDIT-TOOL-1`), paste `test_paste_state`, `test_paste_transition`, `l4-model test_paste_self_loop_auto_routes` (a pasted self-loop drops its route and auto-routes, `EDIT-EDGE-22`), `l2 copy-paste`, drag `test_body_drag`; select overlapping leaf `l4-scene test_select_over_composite` (`EDIT-TOOL-12`); tree drag `l4-model test_tree_drag_flags` (`EDIT-TOOL-13`); comment links drawn with the transition tool `l4-links test_link_draw_tool`, `test_link_draw_to_transition`, `test_link_draw_refused`, `test_press_without_drag`, `l2 subject-draw` (`EDIT-TOOL-15`); the fragment dialog `l4-dialog test_fragment_dialog`, `test_fragment_dialog_transition` and its Fragment row `l4-properties test_subject_edit` (`EDIT-TOOL-16`); Comment the Selection `l4-links test_comment_selection`, `l2 comment-selection` (a `--text` case) (`EDIT-TOOL-17`); centring `l2 center`, `undo center-undo`, `l4-window test_center_actions`, `l4-log test_center_logged` (`EDIT-TOOL-18`); snap `test_snap_corner`, `test_resize_snap`, `l4-model test_snap_to_grid` (`EDIT-TOOL-8`), `l2 snap-alt`, `test_snap_alt_suspends` (`EDIT-TOOL-9`), `l2 snap-default`, `l4-log test_snap_state` (`EDIT-TOOL-14`); `l4-tabs test_delete_selected`, `test_delete_tree_only`, `test_delete_architecture` (Delete on with something to delete, an element clicked in the tree before kept, `EDIT-TOOL-19`) |
| HIST   | `undo`/`redo-all` layer, `undo-all`, `test_gesture_recording`, `gestures-undo` |
| IO     | `save-*`, `l1-*` dumps, `reconstruct-*`, export `test_export_image`, default export name `l4-dialog test_export_default_name` (`EDIT-IO-2`), the svg source `export-svg-metadata`, `-modified-reject`, `-png-reject`, `l4-dialog test_export_svg_source`, `l4-markdown-tools test_record_svg_source`, `test_render_diagram_file` (`EDIT-IO-8`), the refused `l0-do-activity`, `l0-two-regions`, `plugin-unsupported`, `git-compare-unsupported`, `l4-model test_unsupported` (`EDIT-IO-10`), `l3-*` |
| META   | `l2 update-meta`, `inspect-reject update-meta`, the `meta` diagram; META-1 (node hidden) via the `l1` scene dump; META-6 (CGML_COMPONENT hidden by default) via `l4-scene test_component_comment_hidden` + the `components` `l1` scene dump, and deletable from the tree without a scene item via `l4-window test_delete_component_formal_from_tree`; META-5 distinct machine names via `l4-model test_unique_machine_name` (NewSM dedupes the default name) |
| DOC    | `tabs-*` (the document verbs with the `== tabs` dump, `EDIT-DOC-2/3/5/9`; `tabs-save-*` and `plugin-save*`, `EDIT-DOC-11`), `l4-tabs` (the tab line, the re-targeting, the prompts, the commands of a diagram back after each other kind of tab, `EDIT-DOC-1..8,10`), `l4-window test_open_terminal` (the button after Export, the File entry, enabled for a tab with a file, the terminal of `TERMINAL` started in the folder, none found reported, `EDIT-DOC-12`), `l4-window test_title_platform` (the platform before the mode marker, none without it, a text tab, a metadata edit and its undo, `EDIT-DOC-19`); the disk check `l4-disk` (the state of a file, the same, touched, changed and gone, the racy time; the bar of a clean tab and its Reload, a touch, the bar of an edited tab and its answers, a gone file modified until its bytes are back, Close, a file not read, the Save asked and refused in the batch, the bar of the active tab, a text tab with its cursor, the watcher of a written and of a renamed-over file, `EDIT-DOC-13..17`; `test_text_reload_undo` the text reload undone, the tab modified, `test_clean_keep` Keep of a clean tab, `test_git_follow` the end of a git verb reading a clean tab without a bar, `test_tab_mark` the icon and the tooltip of a background tab, `EDIT-DOC-14/15/20`) and the `disk-*` cases, a second tab writing the file of the first (`disk-reload` the bar of a clean tab then Reload, `-clean-keep`, `-edited`, `-keep`, `-answer-reload`, `-compare`, `-save-reject`, `-answer-reject`, `EDIT-DOC-18`) |
| INSPECT| `inspect-reject-*` (editing refused under `--inspect`, `EDIT-INSPECT-1`); `inspect-render-*` (stored-geometry render vs a good image, `EDIT-INSPECT-2`) |
| UI     | `l4-translation` (`EDIT-UI-1/3`: the bundled languages, the Preferences selector, the Russian menus, Qt's buttons, the property labels, the default names, the property lookup), `ui-batch-english` (`EDIT-UI-2`), `l4-window test_pane_toggles/test_pane_persist/test_docks_follow_tab/test_dock_titles_bold/test_dock_sizes_on_switch` (`EDIT-UI-6`: the tree, properties, changes and outline docks, their View entries, the close button, the stored choice, the docks of the tab type with the other entries greyed and the choice kept over a text tab, the bold dock titles, the dock sizes kept over the tab switches), `l4-window test_panels_follow_tab/test_panels_toggle/test_panels_order` (`EDIT-UI-9`: the buttons of the tab's docks, hidden without git, a button = its View entry both ways, the close button and Git > History, Panels before the plugin toolbars after a rescan), `l4-modes test_new_markdown_button` (`EDIT-UI-10`: the new documents lead the main toolbar), `l4-plugins test_toolbar_rows` (`EDIT-UI-11`: the two rows, Zoom whole in a narrow window, nothing moved by it), `l4-modes test_compare_saved/test_text_compare` (the Changes dock of a diff tab, closed and shown again), `l4-plugin-core test_config_data_home` (`EDIT-UI-7`: the ini file under `CYBERIADA_PRO_CONFIG_HOME`, the user plugin folder under `CYBERIADA_PRO_DATA_HOME`) |
| PLUG   | the `plugin-*` cases: discovery and rejection (`EDIT-PLUG-1..4`), variables and secrets (`EDIT-PLUG-8..11`), the results and failures (`EDIT-PLUG-12..20`), save and cwd (`EDIT-PLUG-25`), the batch contract (`EDIT-PLUG-27/28`); the `open` result `plugin-open*`, `plugin-script-open`, `l4-plugin-core test_read_open_list`, `l4-plugin-modes test_open_result` (`EDIT-PLUG-65`, `EDIT-DOC-2`); the machine parameter `plugin-machine*`, `l4-plugin-core test_machine_values`, `l4-plugins test_machine_dialog` (`EDIT-PLUG-66`); `l4-plugin-core`; `l4-plugins` for the window (the manager switch acting at once on the menu and the toolbars, the other toolbars kept in place, `EDIT-PLUG-30`; `EDIT-PLUG-5..7`, `EDIT-PLUG-15`, `EDIT-PLUG-17` with the output following its tail, `EDIT-PLUG-21..24`, `EDIT-PLUG-29..32`, `EDIT-PLUG-35`); the sessions: `list-session`, `session-*` (`EDIT-PLUG-36..38`, `EDIT-PLUG-47/48`), `l4-plugin-core` (the session block, the channel), `l4-plugins` (`EDIT-PLUG-39..46`, `EDIT-PLUG-49`); the conditions: `list-conditions*`, `conditions-*` (`EDIT-PLUG-50..55`; `conditions-git*` with a `.git` directory made by the test), `l4-plugin-core` (their parsing, the tokens, the programs and the variables, the document facts, the `.git` lookup), `l4-plugins test_conditions` (the menu and the plugin manager follow the document, a Save As, a `.git` made after the open); the plugin verb of the script: `plugin-script-*` (`EDIT-PLUG-61/62/64`), `plugin-actions`, `plugin-script-diff*` (`EDIT-PLUG-63`) |
| MODE   | stage 1: `mode-inspection`, `mode-leave` (`EDIT-MODE-6`, `EDIT-INSPECT-4`), `mode-read-only`, `mode-read-only-reject`, `mode-inspection-flag` (`EDIT-MODE-4/16`), `l4-tabs test_inspection_tab/test_inspect_unsaved/test_read_only_flag/test_open_inspected` (`EDIT-MODE-1..6`), `l4-model test_read_only` and the loose endpoint recovered on leaving (`EDIT-INSPECT-4`), `l4-window test_save_enablement` (the Document menu); stage 2: `mode-fa`, `mode-fa-undo`, `mode-fa-open`, `mode-new-fa`, `mode-fa-inspect` (`EDIT-MODE-5/6`), `mode-fa-tool-reject` (`EDIT-MODE-7`), `l4-tabs test_fa_mode/test_new_fa/test_fa_check/test_fa_symbols` (`EDIT-MODE-5/7/8/9`), `l4-window test_menu_refactor` (File > New, Check, FA symbols); stage 3: `mode-text-open`, `mode-text-switch`, `mode-new-text` (`EDIT-MODE-13/16`), `mode-markdown-ro` (`EDIT-MODE-14`), `l4-markdown` (`EDIT-MODE-14/17`), `mode-markdown-pdf`, `mode-markdown-export-reject`, `mode-text-export-reject` (`EDIT-MODE-16/18`), `l4-markdown test_pdf`, `l4-modes test_markdown_export` (`EDIT-MODE-15/18`), `l4-modes test_read_only_button` (`EDIT-MODE-4/15`), `l4-modes test_new_markdown_button` (`EDIT-MODE-13`), `l4-modes test_markdown_links`, `l4-highlight test_markdown_spans` (the targets, `EDIT-MODE-28`), `mode-text-reject`, `mode-text-edit-reject` (`EDIT-MODE-3/16`), `l4-modes` (`EDIT-MODE-13..15`), `l4-highlight test_languages` (the five built-in languages); stage 4: `mode-compare-saved`, `mode-compare-refresh`, `mode-compare-reject`, `mode-diff-reject` (`EDIT-MODE-10..12/16`), `l4-modes test_compare_saved/test_compare_refresh/test_compare_tab` (the marks, the change list, Geometry, Refresh, a closed source, a tab as the base), `l4-modes test_compare_fields` (the border of a machine, the tinted names, guards and actions, the change column in view, `EDIT-MODE-11`); stage 7: `l4-textdiff` (the rows, the pairs ahead, the word spans, the hunks, the empty sides, Ignore Whitespace, the equal rows a longest common subsequence of 300 random texts, a large text of no common line in time, `EDIT-MODE-20..23`), `mode-text-compare`, `mode-text-compare-whitespace`, `mode-text-compare-tab`, `mode-text-compare-reject` (a file and a tab as the base, Next and Previous Change, Ignore Whitespace, Refresh, the `== text diff` dump, `EDIT-MODE-19/22/23/25`), `l4-modes test_text_compare` (the rows and the fillers of both sides, their numbers, the change list, the actions of the tab, the ends of Next and Previous Change, a row clicked, Copy and Find of the focused side, Refresh after an edit, the grab `text-diff.png`, `EDIT-MODE-19..24`), `l4-window test_menu_refactor` (Text diff, Next Change, Previous Change, Ignore Whitespace in the Document menu); stage 5, the set `modes`: `plugin-list-modes` (an unknown mode and result as warnings, a `modes` of a wrong type and a `diff` action in a diff mode rejected), `plugin-modes-default-inspect`, `plugin-modes-refused`, `plugin-modes-mixed`, `plugin-modes-inspection` (`EDIT-PLUG-56`), `plugin-modes-future`, `plugin-modes-next` (`EDIT-PLUG-56/59`), `plugin-modes-text-replace`, `plugin-modes-text-same`, `plugin-modes-text-new`, `plugin-modes-text-input` (`EDIT-PLUG-57`), `plugin-diff-result`, `plugin-diff-result-label`, `plugin-diff-result-empty`, `plugin-diff-result-missing` (`EDIT-PLUG-58`), `plugin-diff-text-result`, `plugin-script-text-diff` (a text diff tab of a text base, Refresh running the action again, `EDIT-PLUG-58`, stage 7); the set `lang`: `plugin-list-lang` (a name clash, a malformed, a missing and an outside file skipped with warnings, a plugin of languages only, a `languages` of a wrong type rejected), `plugin-lang-open`, `plugin-lang-none`, `plugin-lang-run` (`EDIT-PLUG-60`); `l4-plugin-modes` (the gate per tab, the text lock and undo step, the line link, Refresh running the plugin again and failing without its tab, a language switched off and on again by the plugin manager switch alone, its action of the language mode usable again, then a Rescan, `EDIT-PLUG-30/60`, the `files` link click); stage 8, JSON: `mode-json-open`, `l4-highlight test_languages` (the JSON spans, a `json` fence), `l4-modes test_extension_modes/test_json_text` (`.json` opened, created, its extension) (`EDIT-MODE-13`); stage 9: `l4-json`: the check by a table of texts, valid scalars, an empty text, a byte order mark, a hundred thousand brackets (`EDIT-MODE-26`), the underline, the margin and the bar after a replace, an edit checked later with the underline moving, the find marks beside it, the bar click, a read-only tab showing its checked source, another mode dropping it all (`EDIT-MODE-26`), `mode-json-error` and the `error:` line of `mode-json-open` (`EDIT-MODE-16/26`); File > Open on the active tab `l4-dialog test_open_filters`, `test_open_follows_tab`, `l4-modes test_open_file_mode` (`EDIT-MODE-13`: a filter per language, the tab's type and folder first) |
| FIND   | `l4-find`: the matcher and its options (`EDIT-FIND-2`), the bar, its keys and the counter (`EDIT-FIND-1/3`), the text-tab marks, the rendered page and the selection left (`EDIT-FIND-4/5`), the canvas walk, the boxes, the cut text and the navigation (`EDIT-FIND-6/7`), the marks after an edit and an undo (`EDIT-FIND-8`), an export without the marks (`EDIT-FIND-4`), the tab switch and the diff tab (`EDIT-FIND-9`) |
| KEYS   | `l4-keys`, the keys going through the shortcut dispatch of the window, which the batch `key` verb passes by; stage 1: the keys as text, the default keys, the keyless entries and no key twice (`EDIT-KEYS-1/8`), the stored changes in a second window and their reset (`EDIT-KEYS-4`), the tool letters on the canvas, with the toolbar hidden and rebound (`EDIT-KEYS-1/6`), the letters and Del typed into a text tab and the find field (`EDIT-KEYS-5`), Esc in the find bar (`EDIT-KEYS-11`), Go to Line and its dialog (`EDIT-KEYS-7`); stage 2: the Shortcuts page, its rows, the filter, Assign, Add and Clear on a copy, Apply, Cancel and Ok (`EDIT-KEYS-2`), the holder named, asked and giving its key, the reset of a row and of all (`EDIT-KEYS-3`), Reset of the Preferences (`EDIT-KEYS-4`), the keys pressed into the field one replacing another, two keys of an action both acting, a stored chain of keys clashing with its first key (`EDIT-KEYS-2/3`); stage 3: Del on a focused point and on the transition alone (`EDIT-KEYS-9`), Save enabled by an edit, saving the text typed and writing nothing after an unchanged one (`EDIT-KEYS-10`, `EDIT-IO-7`), a tool letter typed into a name, Esc in the edit of a name, an action and a transition label (`EDIT-KEYS-5/11`), `Ctrl+Y` and the rebound Undo and Redo in a text tab (`EDIT-KEYS-12`); `test_close_panel`, `test_close_panel_focus`: View > Close Panel stepping from the armed tool to the find bar and the plugin dock with its Git output, on the canvas and in a text tab, the canvas edit first, the focused dock and find field first with the focus given back, a rename in the tree keeping its Esc, the key rebound (`EDIT-KEYS-13`) |
| AUTO   | stage 1: `l4-autoreplace`: the default rules, the longest and the switched-off pattern (`EDIT-AUTO-1`), the Markdown exclusions by a table of texts (`EDIT-AUTO-4`), typing into a name and an informal comment body (`EDIT-AUTO-2`), into an action, a transition label, a language and a plain text tab (`EDIT-AUTO-3`), a Markdown tab with its code span, rule and comment, a paste and a read-only tab (`EDIT-AUTO-2/4/5`), Backspace and Undo giving the pattern back, which stays (`EDIT-AUTO-6`), the switch and the rules stored when not the default (`EDIT-AUTO-8`); `l2-auto-type`: the batch `type` verb in a name, a comment and an action, `edit-text` as written, by the dump and the saved file (`EDIT-AUTO-2/3/5`); stage 2: the Autoreplace page, a rule switched off, changed, added and dropped, a pattern never twice, Apply acting on the open text, Cancel, Restore defaults, Reset of the Preferences (`EDIT-AUTO-7`); stage 3: a watched line edit, its `textEdited`, a set text and a value line (`EDIT-AUTO-1/3/5/6`), the text dialog of a description, a Markdown body and a behaviour, the name row and the id row of the properties panel, the rename of the structure tree (`EDIT-AUTO-2/3`) |
| COLOR  | stage 1: `l4-colors`: the built-in schemes, complete, White as the canvas colors, Dark yellow on blue (`EDIT-COLOR-2`), the code of a Dark text tab: the words and the signs white, the strings light cyan, the numbers and the preprocessor lines green (`test_dark_code`, `EDIT-COLOR-2`, `EDIT-TEXT-7`), the palette, the margin and the highlighting of a text tab by the current scheme, in another mode and a tab opened later, the canvas formats and a bare highlighter in White (`EDIT-COLOR-1`), a scheme or a color changed re-colouring an open tab, its text, history and marks kept (`EDIT-COLOR-5`), the stored keys, the read back and the fallbacks, a user scheme stored without the operator and the preprocessor colors or the block cursor colors (`EDIT-COLOR-6`), the rendered page black on white under Dark (`EDIT-COLOR-7`); stage 2: the Text page beside the font, the list, a swatch per color, the preview following the scheme shown and an edited color, Cancel, Apply re-colouring an open tab, Ok, a new dialog showing the stored schemes (`EDIT-COLOR-3`), Copy under a free name in any case, Rename, a built-in one not renamed, Restore while changed, Delete giving way to White, the id free again (`EDIT-COLOR-4`), Reset of the Preferences (`EDIT-COLOR-8`); the editor font: bundled 12 pt by default in a text tab, a size and a family re-fonting an open tab with its tab stop, the diagram font and its signal untouched, a new editor (a diff side) taking it, the rendered page not, the stored keys; the font row of Text editors, the preview, Apply, Cancel and Reset, the labels Diagram font and Text editors (`EDIT-MODE-27`); the cursor of the text editors `l4-colors test_editor_cursor` (`EDIT-MODE-29`: the line, the block in every editor and after a font change, stored, the page row and its preview, Apply, Reset), `test_block_cursor_steady` (the block the same pixels of the window through more than a blink of the system, gone without the focus, its old place repainted after a move, one space wide after a font change), `test_block_cursor_colors` (the block filled in the scheme's Block cursor color, its character in the Text under the cursor color on the pixels of the plain character, the end of a line filled, a changed color repainting it, Dark, a text tab by the current scheme, an editor without a scheme - a text diff side - in its palette's text and base), `test_block_cursor_scroll` (the window shows what a full repaint draws - no trail - after the arrow, page, wheel and sideways scrolling, the lines wrapped too); the long lines `l4-colors test_editor_wrap`, `l4-modes test_wrap_action` (`EDIT-MODE-30`: scroll by default, wrap at any character, the fringe rows, a text diff side scrolling, the page row and its preview, Apply, Reset, View > Wrap Long Lines); the mode line `l4-colors test_mode_line`, `l4-modes test_mode_line_action` (`EDIT-MODE-31`: the parts of a Markdown, a Plain text, a C++ and a JSON tab, the position after typing, a tab and a move, the state after an edit, a save, an undo to clean and read-only, the selection count, the fill part and its click, under the error bar, the preview page, none on a text diff side and the scheme preview, the scheme colors, View > Mode Line, stored, Reset) |
| MD     | the toolbars `l4-modes test_mode_toolbars` (`EDIT-MD-1`: per tab kind, the greyed entries, a closed toolbar stays closed), the toolbar places in `l4-window test_menu_refactor`, `test_center_actions`; Insert Image `l4-markdown-tools` (`EDIT-MD-2..4`: the paths and the labels, the image edits, the proposed targets, the copies and the clashes, the inserted line and its undo step, the dialog, the crop drag, the window actions, the pasted and dropped images), `md-insert-image` (a cropped copy, a clash kept both, the same content reused, a line, a folder, an escaped alt), `md-insert-image-svg-edit-reject`, `-untitled-reject`, `-option-reject`, `mode-markdown-image-diagram-reject`; the diagram images `l4-markdown-tools` (`EDIT-MD-5..7`: the image scan, the diagram of an image, the digest, the update with its font, the Insert Diagram dialog, the window actions, a rendered link opening its tab), `md-insert-diagram` (a copy with its image, the same diagram reused, a folder and a line, the update none and all), `md-insert-diagram-reject`, `md-update-diagram-images-reject`; Check `l4-markdown-tools` (`EDIT-MD-8`: the links, the headings, the findings, an open tab's text, the diagram findings, F7 and the Diagnostics click to the column), `mode-markdown-check` on `texts/markdown-broken.md`, `mode-markdown-check-reject`; Insert Link `l4-markdown-tools` (`EDIT-MD-9/10`: the files below a folder, the link line, the inline insert and its undo step, the dialog, a keystroke kept, `file.md#anchor` at the heading in the source and the rendered page, Ctrl+K), `md-insert-link`, `md-insert-link-reject`; the preview `l4-markdown-tools` (`EDIT-MD-11`: the source lines of the rendered blocks, the scroll to a line, the splitter page, the re-render and its kept scroll, the cursor followed, read-only, View > Preview), `mode-markdown-preview`, `mode-markdown-preview-reject`; the outline `l4-markdown-outline` (`EDIT-MD-13..16`: the tree of the texts, the model under `QAbstractItemModelTester` through the edits, undo and redo, the kept rows, no reading while hidden or in the background, the tree and the source following each other, the rows of an out-of-date outline), `md-outline`, `md-outline-edited`, `md-outline-none` (`EDIT-MD-17`: `--dump-outline` of `texts/outline.md`, after a script, `(none)` for another tab); the fill `l4-text-fill` (`EDIT-MD-18..23`: the units, the prefixes and the break points by a table of texts, the blocks never filled, the cursor kept, Unfill, the Plain text indents, typing past the width with a Space and a Return, off by default, Undo joining, after an autoreplace, the actions by the tab kind with their keys and the toolbar group, the Preferences row, Apply, Reset, the stored keys), `md-fill-paragraph`, `md-unfill-paragraph`, `md-fill-text-width`, `md-fill-plain` (`texts/markdown-fill.md`, `texts/plain-fill.txt`), `md-fill-reject`, `md-fill-text-width-reject`, `mode-text-fill-reject`; the formulas `l4-markdown-formula` (`EDIT-MD-24..27`: the written text by a table - the kinds, the lines, the dollars, the block starts, the spaces by the neighbours; the formula at a position; the snippets and their slots; every palette entry drawn without errors; the dialog - the preview, the errors, Insert greyed while blank, the kind; the insert, the display paragraph, the edit and their undo steps; the underline and the Ctrl+click in the source, none in code, a locked tab; the action by the tab kind and its key; the flag of the highlighter `l4-highlight test_markdown_formulas`), `md-insert-formula`, `md-insert-formula-untitled`, `md-edit-formula` (`texts/markdown-formula.md`), `md-insert-formula-reject`, `md-edit-formula-reject` |
| LLM    | `l4-assistant-core` (the client against a server on localhost: both protocols, the stream, the repeats, the refusals, Stop, the key masked, `EDIT-LLM-2/12/13`; the tool calls in both protocols and as blocks of the text; the blocks and their states, the summary, the language, the kept file, `EDIT-LLM-8/9/23/24`), `l4-assistant` (the dock, Return, the blocks opened, the unsaved edits, the summary, the limit, the links of an answer, the context, the tabs without a file, a finding, the request tab, the permission, a dialog kept beside its file, in the user folder, moved to the project, of another user, `EDIT-LLM-3..5/8..10/24/29`; the use of the models, its totals and cost, `EDIT-LLM-30`); the batch cases `assistant-ask`, `-files`, `-selection`, `-summary`, `-log` (`--dump-server-log`, `EDIT-LLM-26`), the rejects `-no-profile`, `-no-file`, answered by `assistant/answers.json` (`EDIT-LLM-22`); `l4-assistant-edits` (each operation of a diagram, an architecture and a text, the refusals, the names, the places; Review, Direct, Ask, an outdated proposal, a locked tab, the limit of the requests, the project and its scope, `EDIT-LLM-6/7/12/14..20`; a new document: the names refused, the file that came meanwhile, `EDIT-LLM-28`; the draft and its problems, the lines read taken as names, a new diagram, the layout anew, the boxes of a picture, `EDIT-LLM-31..36`; the context box and the edits of a session, `EDIT-PLUG-70/71`), the batch cases `assistant-review`, `-draft`, `-direct`, `-mode-ask`, `-project`, `-no-proposal`, `-plugins` (the plugins as tools, `EDIT-PLUG-72`), `-cards` and the cards of `l4-assistant-edits` (the runs handed over, `EDIT-LLM-38..42`, `EDIT-PLUG-74`; `interface` and the result of Check, `EDIT-LLM-37`); `mcp-modern`, `-legacy`, `-edits`, `-project`, `-no-file` (`--mcp` over the lines of `mcp/<name>.txt`, `EDIT-LLM-27`) |
| COLL   | `l4-collapse`: the drawn box (`EDIT-COLL-1/2`), the mark alone changed and undone (`EDIT-COLL-3/9`), the cut transitions and the outermost state (`EDIT-COLL-4/5`), the label (`EDIT-COLL-6`), the cut end dragged along the border, to the far side and onto another element (`EDIT-COLL-7`), the links (`EDIT-COLL-8`), the plus, the minus and the row of the properties (`EDIT-COLL-9/15`), the last nested element (`EDIT-COLL-10`), the resize, the move, the drop and the creation tools (`EDIT-COLL-11`), the selection of the tree (`EDIT-COLL-12`), the marks (`EDIT-COLL-13`), the dump (`EDIT-COLL-14`); `l2 collapse`: the verbs, a gesture and the saved document |
| GIT    | `l4-git` (the porcelain records of every kind, the paths of `-z`, the refused outputs, the files, the branches and the log; Use git off and a program not git, `EDIT-GIT-1`; the roots of the folders, `EDIT-GIT-2`; a read waited for and in the background, the ignored files, the watcher, `EDIT-GIT-5/6`), `l4-repository` (the tree and the groups, their order, one column, the markers of the files, the folders and the groups, the status in words, Changed only, Untracked (the rows, the groups, the folder markers, `test_model_untracked`), the files of a selection, the bold open files and the unsaved mark, `EDIT-GIT-4/5/8`; the kinds of the files by name and the painted marker disks, `test_file_kinds`, `test_marker_icons`; the folder line and the icon tools in one row, `EDIT-GIT-3`; `test_docks_right`: one Repository dock at the right apart from the structure tree, its Files and History tabs under the work tree line, Git > File History bringing History in front, no tools overflow, `EDIT-UI-6`, `EDIT-GIT-3/15`; Untracked stored, Ignored not stored, `EDIT-GIT-5`; the dock following the tabs of two work trees, an untitled tab and a file outside, `EDIT-GIT-2/3`; a row opened, a folder toggled, `EDIT-GIT-7`; the folders of a work tree kept, `EDIT-GIT-3`; the stored toolbar, the Git page, Use git off hiding the dock, `EDIT-GIT-1/5`, `EDIT-UI-6`; a save read in the background, `EDIT-GIT-6`); the `git-*` cases on the repositories of their setups: `git-status`, `-unborn`, `-detached`, `-rename`, `-conflict`, `-none`, `-untitled`, `-refresh`, `-ignored` and the rejects `-refresh-reject`, `-repository-reject` (`EDIT-GIT-21/22`); the verbs `git-stage`, `-unstage`, `-unstage-unborn` (`EDIT-GIT-9`), `-discard` (the open tab read again, its edits dropped, `EDIT-GIT-10`), `-mv`, `-rm`, `-mv-reject` (the tab following, an edited diagram refused, `EDIT-GIT-11`), `-commit`, `-commit-amend`, `-commit-reject` (`EDIT-GIT-14`), `-compare`, `-compare-text`, `-compare-reject` (`EDIT-GIT-12`), `-history` (a rename followed, `EDIT-GIT-15`); the branches `git-switch` (the clean tab read again), `-switch-saved` (the unsaved tab saved, the change carried), `-switch-reject` (git refusing the local change), `-switch-merging-reject`, `-branch`, `-branch-from`, `-branch-delete`, `-branch-delete-reject` (`EDIT-GIT-18..20`); the remotes (0.92) `git-fetch` (behind after a push of the other clone), `-fetch-reject` (no remote), `-pull` (a fast-forward, the clean tab read again), `-pull-merge` (a stopped merge then the commit), `-pull-conflict`, `-push` (to the upstream), `-push-new` (an upstream set), `-push-reject` (the upstream ahead, `EDIT-GIT-24..27`); the merge `git-merge-ff` (the compare with `ORIG_HEAD`), `-merge` (stopped before its commit, the commit concluding it), `-merge-conflict` (what the branch brings against the merge base, the diagram holding ours and its tab reading it, the tab against theirs and the base, their changes, `EDIT-GIT-12/29/30`), `-merge-take` (Take Theirs, a side that deleted the file), `-merge-abort`, `-merge-reject` (`EDIT-GIT-28..31`); `l4-repository test_merge_dialog` (the revisions, the count, the files with the both-changed mark, the compares, a refusal kept open, Merge greyed, `EDIT-GIT-28`), `test_merge_conflict` (the summary, ours on disk, the text markers kept, the conflict entries of the context menu and Their Changes, Take Theirs, Abort Merge, `EDIT-GIT-29..31`); `l4-repository test_background_fetch` (the busy line with Stop, the greyed actions and the switch refused while it runs, the counts at its end, `EDIT-GIT-24/25`), `l4-git test_remote_command`, `test_progress_lines` (the service: one command at a time, a failure, Stop; the remotes read; ssh asking nothing; the progress lines); `l4-repository test_branch_label`, `test_branch_menu` (the label of every state, the menu with the current branch checked, a switch reading the tab again, `EDIT-GIT-18/19`); `l4-repository` also: the Commit dialog (its title, the staged rows, the notes, Commit greyed, Amend filling the message, a failure kept open, `EDIT-GIT-14`), the Revision dialog (`EDIT-GIT-13`), the Git menu between View and Plugins with its keys and its greying (`EDIT-GIT-16`), the folder line, the branch line (the button text and the upstream of every state, a long name not widening the dock) and the actions bar apart from the filters of Files, neither overflowing at 300 px (`EDIT-GIT-3/18`, 0.92), the merge button with its arrow (`EDIT-GIT-3/28/31`), Stage in the Git output and a failure there (`EDIT-GIT-17`), Discard asking with No the default (`EDIT-GIT-10`), the History following the current row, the scope, the double click comparing, the alternating rows and the current commit bold (`EDIT-GIT-15`) |
| INDENT | `l4-indent` (`EDIT-INDENT-1..11`): the columns of tables of texts per style - the brackets, the blocks, the labels, the flat namespaces, the substatements, the continued statements, the lists, the preprocessor, the Python blocks, dedents, dedenters and brackets, the comments and strings kept - and the Python levels; the Tab cycle of each style and the left edge of a block; the forms, the minimal edits, the indent-relative points; the keys in a C++, a Python, a JSON, a Markdown and a Plain text tab (Return, Tab anywhere, the cycle, Shift+Tab, a selection, the electric characters, nothing but whitespace inserted outside a Markdown list, the switch off, read-only, one Undo each with the cursor back); the list items of a Markdown tab (`test_list_items`: the bullets, the numbers and their delimiters, the spaces after a marker, the task boxes, a split item, a wrapped item, a nested one, the empty item ending the list, Return before the marker, an item in a quote, in a fenced and an indented code block, in a comment, a Plain text tab; one Undo and the switch off in `test_switch_off`; `test_list_items_fill`: with Fill as you type the item Return leaves filled, an ended list filling nothing and looking at no position past the text); the code blocks of a Markdown tab (the fences, the parts, the keys in a block and in a list item, the prose untouched, Indent Region, the Edit menu); the code dialogs and their headers; the Preferences row, the Edit menu, the storage, Reset. The batch cases `mode-indent-region` (C++), `mode-indent-python`, `mode-indent-json`, `mode-indent-lines`, `mode-indent-with-tabs`, `mode-indent-markdown` (the code blocks of `texts/indent-blocks.md`), `mode-untabify`, the rejections `mode-indent-reject` (a Plain text tab) and `mode-indent-width-reject` |
| PROJ   | the element library (`EDIT-PROJ-8`, `EDIT-PROJ-11`): `elements-shipped` (every definition of `elements/` read clean, in the order of its file), `elements-broken` (each rule of ELEMENTS.md, Reading a definition, on `tests/elements/broken/`), `elements-project` (a project definition shadowing a shipped one); `l4-elements` (the alias of the I2C pins and the label of a port, the keys in the order of the text, the project root and the work tree, the search path with the variable, the user and the system folders, the cache and `rescan()`, the translations and `element-i18n`, the shipped symbols, an id that is a path, the block variants of the devices, of the circuit elements and of the boards with their bus ports). The project (stage 5, `EDIT-PROJ-1..5/9/12`): `project-check` (the entries, their places and descriptions, every rule `PROJ-1..4` on `tests/projects/findings/`, F7 by `check`), `project-program` (a program of the project), `project-none` (a file of no project), `project-new` (a project of a board, one inside it without git, `project open`), `project-*-reject` (a folder of no project, a name of no folder, a folder not empty, an element that is no board, an unknown part or key: exit 4); `l4-project` (ProjectModel: the entries, a file shared inside a work tree; ProjectService: the changes on the disk; the dock: the groups, the markers, the tooltips, the open files and the current one, a closed group, the stored choice, opening an entry, a missing one; the menu; ProjectMaker: the files, the strict reading of both diagrams, the parts, the refused names and folders, a failure leaving nothing, a failed `git init`; the New Project dialog; a renamed boundary port in the diagrams around: refused, undone, in a closed file, a clean and an edited tab, `EDIT-ARCH-26`). The platforms (stage 6c, `EDIT-PROJ-10/13`, `EDIT-PLUG-67`): `platforms-project` (the descriptions with the HAL of `tests/projects/box/`), `platforms-broken` (each finding, a description shadowed), `platforms-plugin` (the folders of a plugin, a missing one and one outside), `context-*` (a program, an architecture, no platform, one of no description); `l4-platforms` (the search path, the project HAL of the folder or its parent, the language, a built-in declared again, the rows of the Properties, the lists of the dialogs (the entries with their boards, `(none)`, the boards of the platform chosen alone, a board choosing its platform, the line when none is described), the files of a new project, the tools of a platform, of a block diagram with its mark `[arch, block]`). The checks (stage 6d, `EDIT-PROJ-6`, `EDIT-ARCH-15`, `EDIT-MODE-9`): `check-faults`, a case per rule in `tests/projects/faults/`, `check-clean` (nothing in `tests/projects/box/`), `check-series` (the pins behind the resistors: on either side of an LED, two in a row, a supply net not passed, several pins, two devices on one), `check-wire` (the bends of a wire through two blocks), `check-arch`, `check-program`, `check-automaton` (F7 of each kind), `check-typed` (the events typed in of `events/`, a misspelt one with its nearest, PROG-3), `check-pins` (the event of a pin that is a port, plain and by an alias, PROG-3, PROG-5; that of a free pin right), `check-timers` (ARCH-11 and ARCH-14 of the timers of a board, PROG-4 of one side only), `check-ports` (ARCH-11..13 of the components and the ports), `check-edited` (a tab checked as edited, an undo), `check-unsaved`, the two refusals; the data descriptions (stage 7b, `EDIT-DATA-1`): `check-data` (a case per rule DATA-1..13 in `tests/projects/data/`: `values.json` the values and the programs, `schema.json` the format, `broken.json` no JSON), `check-data-values`, `check-data-broken`, `check-data-program` (F7 of each), `check-data-alone` (outside a project), `check-json-reject` (a JSON of another kind); `l4-data` (the values of a JSON with their places, the units, the literals, the sizes of the types, the symbols in the formulas, the declarations and the names of a code); `l4-checks` (the action by the mode, the outlines till the next edit and never exported, the File column, the rows opening their files, the marks of the dock, a data description as edited in its tab). The sync (stage 7c, `EDIT-PROJ-7/14`, `tests/projects/sync/`: a program with every kind of row, one of two machines run by two architectures that differ): `sync-dry` (the rows, the `sync` lines of `--dump-project`), `sync-apply` (the changed programs, what is left, the findings PROG-4 of it), `sync-undo` (one step), `sync-edited` (the architecture as edited in its tab), `sync-read-only`, `sync-timers` (the timers both ways of `tests/projects/timers/`, two architectures of one program, a name taken, what is left), `sync-timers-undo`, `sync-ports` (the components and the ports both ways: the pin by its number and its name, another pin, use and id, what is left), `sync-*-reject` (an argument, outside a project), `context-wiring` (the active level behind a resistor); `l4-sync` (a value written into a body by a table of texts, a contact between the supply and the ground, the chosen rows, the tabs opened and the active one, the dialog, the menu, the marks of the dock after an edit, an undo, a change on the disk and while it is hidden, the timers in an architecture and its mark, a read-only one, the id asked by `+ timer`, its rename and Delete, a component added, New Port with a refusal and the users of the pin, `EDIT-ARCH-33/34`). The implicit view (stage 6e, `EDIT-ARCH-16`, `EDIT-PROJ-3`): `implicit-view` (`tests/projects/implicit/`: the wires, the settings of the board, the parts not shown, made again in its tab), `implicit-runs` (the architecture that runs the program), `implicit-low` (an LED wired by its `activeLow/ 1`), `implicit-ports` (the ports of a program and the components it uses), `implicit-create`, `implicit-create-named` (beside the program and in another folder), `implicit-*-reject` (a file that exists, an unknown key, no board, an edit, a save and the read-only flag of the view); `l4-implicit` (the menu by the tab, the bar, the view of a program as edited and of a closed one, a program not saved, the pin numbers of a HAL, the strict reading of the created file, the link in `CYBERIADA.md` by a table of texts and in an open tab with and without edits, the dialog). The interface of a program (stage 8f, `EDIT-PROJ-16..18`, `tests/projects/interface/`: two programs of two boards with aliases): `interface-context`, `interface-aliases` (the uses, the aliases, the names typed in and the unknown ones, before and after the edits), `interface-read`, `interface-edit` (the verbs of the aliases), `interface-insert` (the trigger of a transition, an internal transition of a state), `interface-undo` (the document of `-read`), `interface-remove` (the comment of the aliases gone with the last one and made again), `interface-*-reject` (a name that is no identifier, reserved, of the platform, typed in, of another alias, an alias of an alias, an event nothing raises, no such alias, no element for the event, a method), `check-aliases` (PROG-5, a case per mistake), `check-interface` (a part used through an alias); `l4-interface` (the dock: the rows, the icons, the gray and bold names, the tooltips, the actions of a row; a tab of the tree, its front kept across a tab without it, its View entry and close button; the kinds of tabs; the filter and a closed group; the row of the selected trigger; the machine of the selected element; a name inserted into a trigger, a state, a text being edited with the cursor; the notes of a refusal; Add Alias with its reasons, Rename, Change Event, Delete, Change to, each undone; Show Uses; an inspection tab; no platform; an architecture: its rows, the selection both ways, the program opened by a menu and its find bar, an implicit view) |
| DATA   | the table (stage 7d): `l4-data-edit` (the text after each edit of a quantity, a code name and a store: only its characters changed, the refusals; `EDIT-DATA-12`); `l4-data-table` (`EDIT-DATA-9` the dock, the menu and the batch open, the command line, a listed file, a finding, a link of a Markdown page from its source and from the rendered one, the other tab at the same place, one mark, one history and one save, the close of one and of the last, the read-only flag, the bar of an invalid text, the bar of the disk; `EDIT-DATA-11` the keys, the refusals, Tab, the lists, the new rows, Del, Copy; `EDIT-DATA-13` the icons of the programs and their click, the Properties of both tabs, the stores; `EDIT-DATA-1` the marked cells and the rows of the Diagnostics; the grab `data-table.png`); `data-table` (`EDIT-DATA-10`: every kind of a quantity of `tests/projects/data/`), `data-edit`, `data-text` (the same in the text), `data-delete`, `data-stores`, `data-sync` (the programs after the sync), `data-compare`, `data-*-reject` (a read-only tab, a value of an observed quantity, the only store, another mode, a JSON of another kind, a diagram). The records (stage 7e): `l4-record` (the lines of a device and of a file, the stores, the findings; a device until Stop, a tab and a window closed while it records, the changed files with Compare, the dialog; `EDIT-DATA-3..6`, DATA-14, the protocol 2 of the sessions, `EDIT-PLUG-68`; the grabs `record-*.png`); `record-run`, `record-store`, `record-import*`, `record-changed` (`EDIT-DATA-8`), `record-*-reject` (a change not committed or not saved, an unknown store or build, a scenario refused, a program that prints nothing, a record imported again, Save, no git). The Records tab (stage 7f): `l4-records` (the axes, the units of several records on one, a line a table, the statistics, the intervals, the colors kept and the ninth record refused, the rows of the ticked only; the tick by the mouse and Space, the lists of the axes, the zoom kept, the values under the mouse, a recording that grows, Enter and a double click, the export; `EDIT-DATA-7`, `14`; the grabs `records-*.png`); `records-*` of `tests/projects/plots/` (the list with its findings, `plot` with its axes and its three drawings, the ticks kept; `EDIT-DATA-8`), `records-*-reject` (an unknown record, axis or drawing, a record of another version, no tab, Save, a mode). The frames of the quantities (stage 8, `EDIT-DATA-2`): `l4-quantities` (the places of the symbols in a table of formulas, the rectangles of the drawn ones, the hover, the source, the rendered page and the preview with their frames, the pointer and Ctrl+click to the table, a wrapped line, the edits of `data.json` with a broken text, a file outside a project, the switches, the colors, a PDF without frames, the Preferences; the grabs `quantities-*.png`); `quantities-page` (with JKQTMathText only), `-outside`, `-none`. The update from the ontology (stage 8b, `EDIT-DATA-15`, `16`, `tests/projects/ontology/`: a quantity per change, two pages and two descriptions): `data-update-dry` (the rows), `data-update-apply` (the ticked ones, the named ones, an undo step), `data-update-add` (what the text proposes, a variable, the second description), `data-update-*-reject` (a value of the architecture, a quantity nothing changes, a missing kind or unit, a symbol with a quantity, an id in use, no project), `check-data-ontology` and `check-data-pages` (DATA-9, 16 to 19 of the project and of one description); `l4-data-update` (tables of symbols, equations, units and numbers of a text, the changed letter of a symbol, the dialog with its ticks, reasons, keys and lists, the menu and the bar of the dock, a description that cannot be read or edited, the mark of the dock after an edit, an undo and a change on the disk). The names of the programs (stage 8g, `EDIT-DATA-17`, `EDIT-PROJ-19`, `tests/projects/names/`: a program with every kind of declaration, a header of `Init Scripts` and a data description): `check-names` (PROG-6 with the nearest name; the macros, the enum, the types, the labels, the scripts and the names of the platform known), `sync-names` (`project write-constants`: written once, an edit keeping the lines of the data and the author's own, undone), `data-names`, `data-names-reject` (`describe-name`: the proposal, a quantity, a new one, undone; a described name refused), `plugin-constants-written` (the lines written before an action of a plugin of platforms); `l4-data-table` (the grey row and its Kind cell, the kept line), `l4-sync` (the fixes of DATA-10, DATA-11 and PROG-6, the context menu of the Diagnostics). The calibration (stage 9, `EDIT-DATA-18..20`, `tests/projects/calibration/`): `l4-calibration` (the TeX read and what is refused, the laws linear in what is found, the laws of the page with their reasons, the fit against the formulas of a line, the units, no result, the file, the window with its stretches, readings, checks and keys, a level drag, another law, a calibration continued after its record is gone, Apply with its undo and a read-only table, the two entries; the grab `calibration.png`); `calibrate-line`, `-known`, `-again` (`--dump-calibration` and the table), `calibrate-*-reject` (each reason of the window), `check-data-calibration` (DATA-20, `tests/projects/calibrated/`, a quantity per finding). The checks and the sync are in PROJ |
| ARCH   | the timers of a board (stage 8c, `EDIT-ARCH-32`, `tests/projects/timers/`): `arch-timers-read`, `-render`, `-edit` (the verbs, the board grown), `-undo` (the document of `-read`), `-gesture` (a double click on `+`, a timer selected and deleted, the board dragged by one), `-context`, `-*-reject` (a type, a name taken, no board, a record of a timer); the components and the ports of a board (stage 8d, `EDIT-ARCH-33/34`, `tests/projects/ports/`): `arch-ports-read`, `-render`, `-edit` (a component added, a port made, put on another pin and of another use), `-undo`, `-gesture` (the double clicks on a gray component and on a pin, a wired pin selected by its port), `-context` (the ports by their numbers), `-*-reject` (a component twice, an unknown one, a pin taken, none or without the capability, a name taken, a built-in renamed, a type with no pin, the limit of the micro:bit); the block diagram (stage 8h1, `EDIT-ARCH-38`, `EDIT-ARCH-43`, `tests/projects/blocks/`): `arch-blocks-read` (the squares of the signal ports, the board without its supply pins and with its bus ports), `-render`, `-edit` (a square placed, lines to a pin and to the bus port, two displays on the bus, a named pin, F7 telling the circuit lacks them), `-undo`, `-context` (the pins of the program by the lines), `-*-reject` (a circuit element, a junction, a line ending on a line, a bus port on a pin, the scheme changed, the Junction tool, a tool of the circuit, `set-implements`), `arch-new-blocks` (`new-architecture ... scheme=block`), `arch-new-scheme-reject`, `check-blocks` (ARCH-10 of a bus port on a pin, ARCH-12 of one linked to none, ARCH-13 of a pin of the bus taken); the circuit implementing it (stage 8h2, `EDIT-ARCH-39/40`): `arch-circuit-read` (the titles, the run chip, the timers and the components of the board drawn from the block diagram, the `Owner:` lines), `-render`, `-edit` (a resistor changed, a device of the circuit only, its ARCH-18), `-undo` (`set-implements` removing it too), `-implements` (no `implements/`: a board of nothing more), `-gesture` (a double click on a component and on a timer of the board, refused), `-context` (the pin behind R1, the title of the block diagram), `-*-reject` (a parameter, a title, `run/`, a timer added and deleted, `update-meta implements`, itself), `check-circuit`, `check-blocks-project` (clean by F7 and by Check Project), `check-pair-*` (`tests/projects/pair/`, a folder of no project: two circuits of one block diagram, another pin, type, device and data link, an owned record stored, a scheme unknown, a file missing, a circuit implemented, a block diagram with `implements/`, a resistor and a junction); Sync Schemes... and the Create commands (stage 8h3, `EDIT-ARCH-41/42`): `schemes-dry` (the rows of `tests/projects/pair/` from either file), `-apply`, `-apply-circuit` (both tabs: the screen beside the board on A4 and A5, the heater on D9 in the block diagram, what is left and its check), `-undo` (one step a tab: the circuit as read), `-read-only`, `-agree`, `-none-reject`, `-argument-reject`; in a fresh folder seeded from the examples (`SEED`, the overview `tests/projects/schemes/CYBERIADA.md`): `schemes-create-circuit`, `-create-blocks` (the file, its link next to the other's entry, both checked clean, an LED on its pin by its cathode), `-create-blocks-circuit` (the circuit with `implements/`, its owned records gone), `-create-undo`, `-create-named` (not linked), `-create-*-reject` (a file that exists, the wrong scheme, unsaved, a pair already, `implements/` already); the block diagram the default (stage 8h4, `EDIT-ARCH-43`): `schemes-sync` (Sync Configuration... of the circuit, then of the block diagram made of it: a title given on the block diagram alone, the active levels from the circuit), `schemes-sync-alone` (the implicit block diagram of `tests/projects/implicit/low.graphml` created: no active level without a circuit, `activeLow/ 1` of the program kept), `implicit-*` (the view a block diagram: an LED by its anode, both displays on the bus port), New Project writing `scheme/ block` (`l4-project`), the Scheme box of New Architecture... (`l4-window`); the reading of an architecture (stage 3, `EDIT-ARCH-1/2/4/6/7/11/13/14/17/22`): `arch-dump-*` and `arch-render-*` on the seven examples of the compat suite, an unknown type, a run chip and the systems of every state of their reference (`arch-references`: read, missing, unreadable, another kind, a cycle, none) (the document and its items: the virtual ports, the routes, the nets; the drawing), `arch-render-links-text`, `arch-render-leads-text` (the title and the parameters of narrow blocks beside the line to their top port; `EDIT-ARCH-27`), `arch-render-semaphore-text` (the names of the lone side ports beside the symbol, on their line; `EDIT-ARCH-4`); `arch-open` (the run chip opens its program in a tab), `arch-link`, `arch-link-read-only` and `arch-gesture-link` (a click on a link icon opens the file, in a read-only tab too, a drag from it moves the block; `EDIT-ARCH-18`), `arch-save` (Save As keeps the document). The editing (stage 4b, `EDIT-ARCH-8..13/17/24`): `arch-edit-elements` (new, title, parameters, run, rename, move, a port moved), `arch-edit-wires` (routed, with stored bends, a junction breaking a wire, a wire ending on a wire, a junction of two joined, of more removed), `arch-edit-rewire` (an end moved onto a computer, a pin, a junction, a wire and itself), `arch-edit-links` (a comment linked to a pin, a wire and by a name fragment, retargeted, a link removed, the note grown to its new text; `EDIT-ARCH-25`), `arch-edit-levels` (a level deleted, a band made over its content, a level moved), `arch-edit-undo` (every edit undone: the document as read), `arch-new` (New Architecture with its board, edited), `arch-edit-save` (written and reopened). The window (stage 4c, `EDIT-ARCH-3/8/9/10/23/24`): `arch-gesture-place` (the element, junction and comment tools by clicks, Esc), `arch-gesture-drag` (an element dropped, a port slid, an inner wire segment moved), `arch-gesture-wire` (a wire drawn with bends, a refused end), `arch-gesture-rewire` (the handles of a selected wire: onto a pin, refused, onto nothing, a click, onto a junction and a wire), `arch-gesture-links` (a comment and its link clicked, the end of the link dragged by its handle, the block under it staying, a link deleted; `EDIT-ARCH-25`), `arch-gesture-snap`, `arch-gesture-snap-tools`, `arch-gesture-snap-levels` (the drags, the tools and the levels on the grid, Alt), `arch-gesture-levels` (into and out of a band, a level by its title, the Level tool), `arch-gesture-delete`, `arch-gesture-undo` (a drag undone: the document as read); `arch-*-reject` (another mode, a state machine tool or verb, a taken id, the metainformation, a wire moved, a forbidden wire, an end moved to one or onto its wire, a bad value, an unknown type, a read-only tab, an element tool of no type, the clipboard, a selected port deleted, an architecture inside itself or of a symbol, the level of the diagram beside the bands and the reverse, a wrong time, a boundary port of another kind, a comment link to the metainformation: exit 4); the sub-architectures (stage 4d, `EDIT-ARCH-1/19/20`): `arch-edit-systems` (the reference removed, changed, given to a computer, a system placed and wired, the level of the diagram), `arch-new-systems` (an architecture of no platform with a boundary port and a system, not saved yet), `arch-gesture-segment`, `arch-edit-route`, `arch-route-reject` (the end segments dragged and the bends dropped on `arch-semaphore.graphml`, whose wire goes back through its own block), `arch-gesture-junction` (a double click on a junction of three wires, then of two, `EDIT-ARCH-10`), `arch-gesture-resize`, `-snap`, `-levels`, `-comment` (the borders of the blocks, the bands and a comment dragged, `EDIT-ARCH-28`); `l4-window` `test_arch_tools` (the tool bar of an architecture, an element tool, Esc, Delete, Route Again, New Architecture), `test_arch_systems` (the System tool and its file dialog, Cancel, the icon opening the inner document, its saved edit seen when the outer tab is back), `test_arch_schemes` (Open the Circuit and Open the Block Diagram by the tab, a line of the block diagram opening the circuit with R1 selected, the wire of a button wired straight), `test_sync_schemes` (the Sync and Create actions by the tab, the file the dialog proposes, Create Circuit out of a project, the tick and Apply of the Schemes dialog, the tab asked in kept in front); `l4-arch` (ArchLayout: the places, the ports on the borders, the routes from their ports; the routings counted, not timed: none for a text of the same size and an undo, one for a move; no two nets near or touching at a bend, `EDIT-ARCH-27`; ArchNets: the connections, the ground and the power nets, a port of its own; the item tree and Z, the net highlight, Compact pins, the board pin tooltip, the properties, the files a double click opens, the link icons and their areas; ArchEditor: the records of a new board stored at the fit of its texts (`test_records_grow`), the units, ARCH-10, the ids, the wire ends, the edits as undo steps, a refusal changing nothing; the drops into and out of a band, a level's kind and time, a segment moved, an end one too, the bends the block of their end covers (`EDIT-ARCH-9/28`), Route Again (`EDIT-ARCH-29`); an end of a wire moved, its undo and the port a comment link holds; the handles, the port under no handle and Esc; every element of every example shown in the Properties and every item clicked; the links of a comment in the Properties and by their handles, the same after a reload and undone; every block of an example dropped on the grid beside its grown neighbours; at every width of every block of eight diagrams the drawn size stays once stored and the symbol clears the names of the ports (`EDIT-ARCH-4`); the zones of the borders and every block, band and note of eight diagrams resized, larger and to the least size (`EDIT-ARCH-28`); the preview of a dragged block and segment black on the drawn canvas at three zooms (`EDIT-ARCH-30`); a double click on a junction of two wires joining them, refused for one and four, with another tool and in a read-only document (`EDIT-ARCH-10`), its icon (`EDIT-ARCH-21`); the Properties edits: a value, a refusal, the id, the ends of a wire, a choice, the rect, the read-only rows; ArchReferences: the states, the kinds, sides and voltages of the ports, the nets kept apart, the findings, the edits of the reference and of the diagram level, a document changed, gone and back on the disk; the timers of a board: the row, the selection, the `+`, the rows of the Properties; the gray and the used components, the ports by their pins, their Properties with the uses and the shared settings, New Port, another platform; the block diagram: the squares of the signal ports at their size, the bus ports of the board, the pins of a bus port and their users, the Scheme row read-only, the tools of the scheme, a circuit element refused; an implementing circuit: the owners and their records, the edits and the gestures of what is owned refused, the rows Implements and Drawn From, a line of the block diagram asking for its device's ports, a bus port's members) |

Requirements with **no dedicated case yet** — the gaps to fill: `SEM-1` (one initial per
level — only the polygon pseudostate drill and the standing law cover it), `TOOL-7` (pan/zoom
not drivable in batch). The first is held by the polygon; the last awaits the editor additions. `NODE-6` (sibling no-overlap) is now
held by `l4-model test_reparent_free_slot`, `l4-scene test_grow_pushes_siblings`,
`test_drop_pushes_siblings` and `l2 drop-push` beside the polygon standing law. Colour (`IO-4`/`IO-5`/`NODE-10`/`EDGE-14`) is covered by `l2 set-color`.

## In-process tests (L4)

The editor sources are built into the `CyberiadaEditorCore` static
library; the executable adds only `main.cpp`. The resources are a part of the
library as well, so the tests get the bundled font and the icons. The L4
tests (`tests/l4/`) link the library and drive the model and the scene
directly under QtTest, offscreen.

`l4-model` keeps a `QAbstractItemModelTester` attached to the model for the
whole run - every reset and mutation is checked against the
QAbstractItemModel contract - and verifies the editing API: the signals
each mutation emits, the id fixup of transition endpoints, the comment
subject cleanup and the transition cascade on element deletion. A comment
subject may address a transition as well; a new element is inserted before
the transitions of its collection, where the library keeps it. The inspected
model refuses every mutation and strips the editable, draggable and droppable
item flags, so an editing handler missing the mode check still cannot damage
the document. The states of one level are told apart by name: the model
refuses an empty or a taken state name on every rename path (the property
view, the tree, the canvas title, the batch `rename`), while the vertices
keep their empty names.

`l4-plugin-core` checks the plugin core without a window: the descriptor
parsing and its rejections, the search path and the shadowing, the interpreter
lookup, the variable expansion with the conditional elements, the values and their
settings keys, the diagnostics file, the runner's cancel, run directory and output
decoding, and the conditions over the facts of a document; the selection order is checked on a bare scene, as the window keeps one selected
element. `l4-plugins` drives the window: the Plugins menu, the plugin
toolbars, the generated dialog, the document lock, the plugin dock with its output tab
per plugin and the plugin manager; it saves pictures of the window, the parameter
dialog, the plugin manager and the dock as
`build/tests/plugins-{window,dialog,manager,dock}.png` for review, compared with nothing.

`l4-text` checks the per-role fonts: the bundled font is found through the
resources of the core library, every role carries its own point size, the
header is bold and the formal comment keeps the bundled family, a size change
reaches the items of that role alone, and the header is re-wrapped afterwards.
The sizes are compared with each other, never with an absolute value.

`l4-scene` checks the scene built from a loaded document: the item map
against the diagram structure, item positions, selection via
`slotElementSelected`, and the live sync — the scene follows the model
through its signals (dataChanged re-syncs an item, rowsInserted builds the
items of new elements, rowsAboutToBeRemoved tears them down before the
model frees the elements), so creation, deletion and reparenting are
driven through the connected scene, including the choice items and the
items of the comments without geometry. A reparent keeps the element's
absolute position in the document coordinates: the model re-expresses the
geometry relative to the new parent inside the same mutation (the scene
adds its own per-level region offset when rendering nested states). The batch mode runs the edit scripts
with the connected scene as well, so every L2 case exercises the sync.
The inspected region follows the document while the edited one is laid out
around the state title, so switching the mode re-derives it. `test_undo_redo`
checks the undo stack: every mutation is one step that brings the exact
document dump back (the file identity included), a refused mutation pushes
nothing, a bracketed gesture is one step, and the clean state follows the save.

`l4-links` checks the comment links (`EDIT-EDGE-6/17-20`): the link items live
beside the element map, keyed by their comment and subject index, are rebuilt
after any structural change and re-pathed on a move; a link to a transition
ends on its path, off the arrow and the label, and stacks above it. A selected
link shows its end handles under the selection tool and its comment in the tree;
the target handle dropped on another element retargets the subject (the item
stays), the source handle slides along the comment border, a resize keeps the
stored ends in place, and the delete removes the subject only. A fragment link
underlines the glyphs of its fragment (a layout hit test under each segment
lands inside the fragment) on every wrapped line and ends at the middle of the
first segment; a text being edited or hidden puts the end back on the border.

`l4-window` drives the main window in process: the undo and redo actions
follow the stack (enabled state, text, effect), the tree follows a restored
document, the modified marker follows the clean state, a clean document
closes without the unsaved changes prompt, and the tree and properties docks
follow their View entries and close buttons, the choice reaching the next
window, every dock title is bold over the regular contents, and six rounds
of switches over two diagrams and a Markdown tab keep the dock and canvas
widths, a narrowed tree widened once to its contents (`EDIT-UI-6`). Open
Terminal sits after Export, is enabled only for a tab with a file, starts a
stub `TERMINAL` in the folder of the file and reports a terminal not found
(`EDIT-DOC-12`).

`l4-properties` checks the property view: an edited rect, point, endpoint or
polyline row writes the model and the scene item in the same call (the state
moves or resizes, its title is re-wrapped), the width and the height rows
refuse what the mouse resize refuses, the label point of a transition is
shown but disabled (the library cannot set it), the inspected view opens no
editor and drops a write, a model change refreshes the rows in place without
adding any, the document `description` metainformation row opens the multiline
dialog while a plain parameter keeps the line edit (its newlines round-trip),
and the name row renames the element and the canvas title while a
name the model refuses reverts once the row is left.

`l4-dialog` checks the file dialogs. The open dialog: the file browser and the
option check boxes really share one window (the options are injected into the
dialog grid layout), the file types (the graphs first, then the Markdown files,
the text files and all files, `EDIT-MODE-13`), the inspection is opt-in (the box is off), and the inspected
document is never given the geometry it does not have - the reconstruction box
is unchecked and disabled while the inspector box is checked. The save dialog:
every writable format is offered, the yEd formats are disabled with the reason
for a document they cannot express, they disable the geometry skipping, and the
skipped geometry disables the other options - the library allows no flag beside
it. The image export dialog derives the file suffix from the selected format.

`l4-log` checks the session logger (see *Session logging* below): a from-scratch
session records `new-sm` first and no start snapshot, and replays on a fresh
empty window to the identical document dump; a left-button gesture is recorded
as `press`/`drag`/`release` with the moves decimated; a model edit inside a
mouse gesture is suppressed (recorded once as the gesture) while an edit outside
one is logged; and a session left without its exit line - a crash - keeps the
`# start` marker with no `# exit`.

`l4-tabs` drives the documents of the window (`EDITOR-SPEC` §4.11): one untitled
document starts without the tab line, New adds a tab, Open takes a clean untitled
tab or adds one and activates an already open file, a switch re-targets the tree,
the undo actions, the title, the zoom and the armed tool, the clipboard pastes
across documents, a modified tab prompts (Cancel keeps it, Discard drops it), the
last tab gives way to a fresh untitled one, Exit activates the dirty background
document for its prompt, a tab switch restarts the log session, the
command-line files open as tabs with the failures reported, and an unsaved
document is titled by its document name in brackets (`EDIT-DOC-10`). The modes
(`EDIT-MODE-1..6`): the inspection of a saved file opens a tab of its own, read
from the file and activated again by a second inspection or an inspected Open,
HSM on it shows the editing tab of the file or converts it in place; an unsaved
document is inspected from its snapshot under its title; the read-only flag
belongs to one tab, marks its title and keeps the edits off; `--inspect` opens
inspection tabs, counted apart from the editing tab of the same file. The FA mode
(`EDIT-MODE-5/7/8/9`): Mode > FA diagram writes `type/ fa`, the undo takes the tab
back, the automaton tools stay and the others say why they are off, a read-only tab
keeps its type; File > New > FA diagram stays an FA until and after its first machine,
an opened file decides; Check fills Diagnostics with the `CGML-FA` rules; View > FA
symbols drops the `entry/` of an FA state only.

`l4-modes` drives the text tabs (`EDIT-MODE-13..15`): the extension of a file names its
mode and the mode its extension; a source file opens in a text tab of its language,
highlighted, with no tree, no element tools, no zoom and no export, and a clean untitled
tab gives way to it; New > Text file, the edits through the window's Undo and Redo, Save
As in UTF-8, the read-only flag of a text; the switch between the text modes keeps the
text and refuses a diagram mode; a read-only Markdown tab shows the rendered document; the
toolbar button with the inspection icon flips the read-only flag while the inspection leaves
the toolbar, and a text tab greys the switches of the canvas view; the toolbar button after New
HSM diagram opens an untitled Markdown text; a diagram tab gets its
canvas parts back; the link targets of a Markdown tab (`EDIT-MODE-28`): underlined, the hand
with Ctrl, Ctrl+click opening a site and an image through recording URL handlers, a `.md` in a
text tab, a `#anchor` on its heading's line, a plain click opening nothing.

`l4-markdown` checks the Markdown rendering (`EDIT-MODE-14/17/18`, `EDIT-TEXT-14`,
`docs/MARKDOWN.md`): the formula spans md4c finds, every image one object, the HTML tags (the
void and the foreign ones, the order inside the tags, an unclosed one, a comment over its lines), the SVG markers
expanded and drawn, the image paths of the base directory, the baseline of an inline formula,
the spaces of the blocks, the quotes (levels, grey text, bars), the heading anchors, the
structures of `texts/markdown.md` and `texts/notes.md` against their good files (before Qt
5.14 without the code language and the list marker the reader cannot set), the read-only tab
of `texts/markdown.md`, the sizes of its objects, and the rendered comments of
`markdown-render-comments.graphml` - the source kept, shown while edited, the fragment links
on the border, the preference switched back, and the PDF of `texts/markdown.md` (a PDF file
of A4 pages, more pages for a longer text, the formulas and the images drawn on its pages).
No glyph is compared: the baseline is a
relation, the arrowhead and the quote bars are shapes without text. `l2-render-markdown`
switches the verb on and off: the dump and the saved document stay those of the source
(`l2-render-markdown-reject`: a wrong argument is a script error).

`l4-highlight` checks the code highlighting (`EDIT-TEXT-7/8`): the language
lookup by name and alias, the code spans of each role, the operators side by side
and a preprocessor line with its strings, numbers, comments and a `\` continuation, a
`#` inside a line, the colours on the
canvas with the bold prefix kept, a block comment across lines, a
`platformLanguage` edit and its undo, two documents with their own languages,
the preference switch, the dialogs, and a plain or coloured export. The Markdown
cases (`EDIT-TEXT-11`): the markup lookup and the comment override, the spans of
each element, a whole quote with its lazy line, the formulas where the reader finds
them (not money, an escaped dollar or code; a display one over its lines; in a heading
and a quote), the comments (a link definition to nothing, an HTML comment over its lines,
not one in code), a fence by its tag, by the document language or in one code
colour, a fence closed on a later line, an element over the lines of its paragraph
(emphasis, a link text, a code span, in a quote and a list item; not over a blank line,
table rows or a heading), an emphasis or a formula closed on a later line re-colouring
the earlier one, the link targets (a link, an image, `<dest>`, an autolink, a bare URL; none
in code), the `markdown-comments` diagram on the
canvas (a `dMarkup` `plain` comment stays plain), a `markupLanguage` removal and
its undo, and the multiline dialog.

`l4-language` drives Document > Language (`EDIT-TEXT-9`): the entries after Read-only,
the choice on an empty document (its first state machine, one undo step), the
choice and Undefined on a loaded file, the properties path with an alias, the
check following the tabs, an unknown loaded value kept for the session, a
hand-typed one shown while current, and the menu disabled in a read-only tab.
Document > Markup (`EDIT-TEXT-12`) follows the same cases: placed after Language,
Plain removes the parameter, an explicit `plain` checks Plain, an unknown `html`
kept in its own session list, the check following the tabs.

`l4-translation` checks the interface language (`EDIT-UI-1/3`) under its own settings
path: the bundled languages and their own names, the system default resolution, the
Preferences selector with its restart note, Apply and Reset; then it installs the Russian
translators and requires every menu text to differ from its English twin (an unwrapped
or an untranslated string keeps its English text), Qt's Cancel button and the property
browser labels translated, the default names of the new elements in Russian and a rename
through the Russian name row. The translators stay installed, so the English cases run
first.

## Batch mode contract

`CyberiadaPro --batch <file.graphml>` opens the document through the same
code path as the GUI (minus the dialogs) and exits. No dialog is ever shown in
batch mode; all diagnostics go to stderr. The window is the tabbed one of the
GUI: the file is its first tab, the document verbs (`open`, `new-document`,
`switch`, `close`, `save`) work the tab line, and the dumps, the save and the export
describe the active tab.

Exit codes:

| Code | Meaning                                        |
|------|------------------------------------------------|
| 0    | success                                        |
| 1    | usage error (bad options, missing file arg)    |
| 2    | document load error (XML, format, semantics)   |
| 3    | internal error (assertion or exception thrown) |
| 4    | edit script error (bad command, unknown id)    |
| 5    | image comparison mismatch                      |
| 6    | plugin run failed (`--run-plugin`, `plugin`)   |

Assertion failures are reported with their `file:line` location (`MY_ASSERT`
throws it as the error message). The error flag is checked after every
stage - the script, the plugin, the dumps, the export and the save - so an assertion
thrown while dumping or saving exits with code 3 as well.

`--no-text` hides all text elements (state titles and actions, transition
labels, comment bodies). Font metrics differ across Qt versions even for the
same font file, and the text sizes leak into the region layout, the transition
rectangles and the rendered pixels - so every test invocation runs with this
option, making the dumps and images identical on any machine. The option is
runtime-only: the GUI and normal exports always render text.

`--text` shows the text elements again, overriding an earlier `--no-text`. The
text metrics cases pass both, so they inherit the rest of the hermetic test
invocation and only turn the text back on.

`--dump-text` writes a `== text` section listing every text item: the owning
element, the role of the text, its font family, point size and boldness, its
position inside the element and its size, rounded to the pixel. It is
independent of `--dump`, so a text case compares that section alone.

`--dump-stack` writes a `== stack` section with the undo stack: the step
`count`, the current `index` and the `clean` state. It is independent of
`--dump` as well; the stack cases (`stack-<name>`) compare that section alone
with `good/<name>-stack-output.txt`, after the named script or with none.

`--dump-tabs` writes a `== tabs` section with the tab line: the document
`count`, then one line per tab with its index, its title (`*` appended when
modified), its mode (`hsm`, `inspection`), `ro` with the read-only flag
(`implicit` for the implicit view of a program) and `active` on the current one
(`EDIT-MODE-16`). The tabs cases
(`tabs-<name>`) pass it with `--dump`, so their good files
`good/tabs-<name>-output.txt` carry the tab line and the active document; a
refused script (a plain `close` of a modified document) is checked by its exit
code alone. The mode cases (`mode-<name>`) drive the Document menu verbs `mode`
and `read-only` the same way, some from an `--inspect` start; a refused edit of a
read-only tab, a cleared flag of an inspection tab and a tool an FA tab lacks exit
with 4. The text cases start from a file of `texts/` and dump the `== text` section
of the active text tab: its mode, file, state, whether it is rendered and its lines,
each after `| `; a diagram mode and a diagram verb on a text tab exit with 4. The
compare cases edit `diagrams/geometry.graphml` and compare it with its saved file; the
`== diff` section holds the base and the target labels, the geometry option, the counts
and the rows by state machine, each with its change and the ids of its sides; an unknown
base and a mode switch of a diff tab exit with 4.

`--dump-platforms` and `--dump-context` write `== platforms`, the platform descriptions with the
project HAL of the active tab's file, and `== context`, what its programs see (`EDIT-PROJ-10`,
`EDIT-PROJ-13`); `tests/platforms/` has hand-written descriptions, so no test needs hsm-to-c, and
`--platform-path` gives them alone.

`--dump-elements` writes a `== elements` section with the element library of the active tab's
file (`EDIT-PROJ-11`): a `folder <origin> <path>` line per folder of the search path, then per
id an `element <id> <kind> "<title>" <origin> <file>` line (`unreadable` for a broken file) with
its `description`, `symbol`, `port`, `parameter`, `header`, `internal`, `finding <severity>
<rule> <line> <message>` and `shadowed <origin> <file>` lines; the paths are relative to the
current folder, so the cases pass `--element-path` (`ELEMENT_PATH` of the runner) and never see
the folders of the machine.

`--dump-project` writes a `== project` section with the project of the active tab's file read from
the disk after the script (`EDIT-PROJ-9`): `project <folder> "<title>"`, an `<role> <file>
<line>:<column> "<title>"` line per entry, then the findings, or `none` outside a project.

`--dump` of a table tab writes `== data`, the file, its state and the rows as shown: the cells
apart by ` | `, a greyed text in brackets, under a code name a line `[<program>: ...]` per program;
then `== properties`, the format and the stores. The data cases (`data-<name>`) compare it with the
tab line.

`--dump-outline` writes a `== outline` section with the outline of the active Markdown tab,
read from its text after the script: the document row, then a heading, an image or a diagram
image per line, indented by its level, or `(none)` for another tab (`EDIT-MD-17`). It is
independent of `--dump`; the outline cases (`md-outline-<name>`) compare that section alone.

`--dump-quantities` writes a `== quantities` section for the active Markdown tab (`EDIT-DATA-2`):
each quantity of its project with its hover, `source:` with a `<line>:<column> <text> <id>` line per
framed symbol, `page:` with the ids framed in each rendered formula by the line of its block (empty
without JKQTMathText), or `(none)` for another tab. The cases `quantities-<name>` compare it alone.

`--strict` loads the document with the library's strict standard checks: the
graph, identifier, marker, name and vertex order requirements are checked in
addition to the format, so a document the default mode accepts may fail with
exit code 2. The GUI open dialog exposes the same mode as the strict check
checkbox.

`--reconstruct` loads the document with the library's geometry reconstruction:
absent geometry is rebuilt, and node geometry violating the standard (e.g. a
pseudostate with rect instead of point geometry) is dropped and rebuilt as well.
Without the option such documents fail with a format error (exit code 2).
The default mode reads the Arena and Lapki dialects: a point on a state or a
comment becomes a rect at that point, `--strict` rejects it. The GUI open dialog exposes the same mode as the
reconstruction checkbox. `--reconstruct-sm` creates the absent state machine
border as well; the library honours it only together with `--reconstruct`,
and the dialog enables its checkbox only under the reconstruction one.

The reconstruction cases (`reconstruct-<diagram>`, `reconstruct-sm-<diagram>`)
load a diagram this way and compare both the scene dump and the saved
document with the good files, so a change in the library's layout - the
shelf placement of the states, the grow-only padding of the authored parents,
the border attachment of the transitions, the repair of malformed node
geometry - is seen in the editor. A complete document is covered too
(`geometry`): the library grows an authored composite state whose child
touches its border, and the good file records that.

Distinct from the open-time flag, the `reconstruct` action rebuilds the
geometry of the document already open. The `--reconstruct` flag is preserving
(it fills only the absent or malformed geometry); the action strips the whole
geometry and rebuilds it from scratch. It is on the Edit menu and the toolbar
next to Delete (with an approval dialog), the batch verb `reconstruct`, and the
model method `reconstructGeometry`. It is one atomic undo step, leaves the
structure untouched, and rebuilds the state machine border only when the
machine carried one. `test_reconstruct_geometry` (L4) proves the atomicity and
the structure preservation. A document with several machines gets every border and the
machines side by side whatever they carried: the `reconstruct-two-sms` L2 case
runs the `reconstruct` verb on `two-sms.graphml` (one machine with a rect, one
without) and compares the dump and the saved file.

The `update-geometry` action and batch verb (the model method `updateGeometry`)
keep the drawn elements and lay out only the geometry-less ones around them,
also as one undo step; the `update-geometry` L2 case runs it on
`partial-geometry.graphml` (the `geometry` diagram with two states stripped of
their geometry) and compares the dump and the saved file.

`--inspect` opens the document in an inspection tab (`EDIT-MODE-6`), as the
inspection box of the open dialog does: the document is read without the
recovery, every model mutation is refused, so an edit script fails with exit
code 4, and the region rectangles are taken from `dRegion` instead of the
layout around the state title. The dumps do not differ: with `--no-text` the
text heights are zero, so both region layouts coincide, which is why the mode
is covered by the renders and not by dumps.

`--service` draws the service objects: the region borders and the coordinate
origins of the scene, the states and the regions. They are a decoration and
say nothing about the mode - the region geometry follows `--inspect` alone -
so the two options are independent and the tests use both. The option is
runtime-only, like `--no-text`: the GUI toggle is a stored preference, and a
batch run must not change it.

`--show-components` draws the `CGML_COMPONENT` formal comments on the scene
(`EDIT-META-6`); they are hidden by default. Like `--service` it is a runtime
override of the stored *show component comments* preference and changes nothing
saved.

`--save-format <format>` chooses the format of the saved document:
`cyberiada` (the default), `yed-ostranna`, `yed-berloga` or `lapki`. The yEd formats
keep a single state machine with the geometry and have no shape for the terminate
pseudostate; the `lapki` format (the dialect read by lapki-client and lapki-compiler)
needs the `platform` parameter and has no formal comments other than the
components and no transitions without a trigger. A document a format cannot express
fails with exit code 3; the GUI save dialog disables such a format and shows the
reason instead.

A batch run starts with snap-to-grid off and the default grid spacing (25),
whatever the GUI settings hold (`EDIT-TOOL-14`). `--snap` turns the snap on and
`--grid <n>` sets the spacing for the run; like `--service` they are runtime
overrides and change nothing saved. The Markdown comment bodies are drawn as their
source unless `--render-markdown` renders them for the run (`EDIT-TEXT-14`).

The batch mode installs no translator (`EDIT-UI-2`): `ui-batch-english` runs a new
document with a state machine and a state drawn by the tools under a profile with Russian
chosen and a Russian locale, and its dump keeps `untitled` and the English default names.

### Plugins

`--run-plugin <id>[:<action>]` runs one plugin action after the script stage
(`docs/PLUGINS.md`, the contract in `docs/PLUGIN-API.md`): no dialog, no stored
value — the defaults and the `--plugin-param <name>=<value>` options only
(`@file` reads a value, `@@` stands for a leading `@`). `--plugin-context <file>` and
`--plugin-edits <mode>` give an action its context and tell what its edits do (`EDIT-PLUG-70/71`). `--llm-profile <file>` gives the
model profile of the assistant and of a plugin (`EDIT-LLM-22`), the stored ones are not read. `--plugin-path <dir>`
(repeatable) replaces the plugin search path; `--list-plugins` prints the
plugins found and needs no document; a run without a document starts from an
empty one. A done run exits 0, a usage error (an unknown plugin or action, a
missing or invalid value) 1, a failed run 6. The plugin's stderr goes to the
editor's stderr; its stdout is captured into the `== plugin` section when a dump
is asked, and copied to stdout otherwise. `--dump` adds `== plugin` and
`== diagnostics` after `== scene`; `--dump-plugin` prints these two alone.

The script runs plugins too (`EDIT-PLUG-61..64`): `plugin <id>[:<action>]
[<name>=<value> ...]` runs the action on the active tab and waits, the values in the
`--plugin-param` syntax, double-quoted when they hold spaces (`\"` and `\\` inside). An
unknown plugin, action or value and a disabled action are script errors (4); a failed run
is not: the script goes on, the reason goes to stderr indented under `the plugin run of
line N failed`, and the batch exits 6 at the end. A session action takes the lines up to
`end` as its verbs, so a script edits, saves, runs and edits again:

```
rename n0 Ready
save
plugin vcs:commit message="rename the idle state"
plugin vcs:compare revision=HEAD~1
switch 0
plugin vcs:commit-session
  answer the second commit
  wait ended
end
```

`--dump` and `--dump-plugin` print `== plugin <n>` and `== diagnostics <n>` for the n-th
run of the script, `--dump-session` prints `== session <n>` for a session one, whatever the
active tab; `--dump-actions` prints `== actions` before them, one line per action of the
enabled plugins on the active tab:

```
== actions
actions:sm enabled
actions:initial disabled: a state machine has no initial state
actions:fa disabled: Open a finite automaton
```

The order after the sections of the active tab is `== actions`, the numbered sections,
then `== plugin` and `== diagnostics` of the `--run-plugin` stage.

A session action (plugin level 2) needs `--session-script <file>`: its verbs drive the
session (`docs/PLUGINS.md`, Level 2, Batch mode), a failed verb exits 6. `--dump-session`
prints `== session`, the messages both ways in the order they went, the fields sorted:

```
== session
sent initialize
model events=CALL_UP,CALL_DOWN,OPEN kind=driven save=true speeds=1,0 steps=event,time ...
state active=idle fired=t0 status=paused time=0
sent event name=CALL_UP params={floor=3}
sent control command=step unit=event
history event=CALL_UP fired=t1 origin=user outcome=fired params={floor=3} time=0.5
state active=moving,up fired=t1 status=paused time=0.5
sent input path=session-stream.log
reply input items={event=OPEN,time=2},{event=CALL_DOWN,time=3}
request ask choices=yes,no text=Open the doors?
sent reply action=accept text=yes
sent shutdown
reply shutdown
```

```
== plugins
echo 0.1.0 enabled plugin-path 1
nointerp 0.1.0 disabled plugin-path 1: the interpreter 'no-such-interpreter' is not found
echo 0.1.0 shadowed plugin-path 2
api2 - rejected plugin-path 3: the api 2 is not supported
extra 0.1.0 enabled plugin-path 3
  warning: unknown field 'colour'
== plugin
action: edit:rename
result: replace
state: done
exit: 0
changes: yes
stdout:
  renamed
== diagnostics
count: 2
warning CGML-6.9-4-4 nMeta line 31: transitionOrder 'transitionFirst' is not admissible
info CGML-6.4-4-2 G9 (absent) line 28: state machine 'G9' contains no initial pseudostate
```

* `== plugins` — one line per plugin folder in the scan order: the id (the folder
  name for a descriptor without a readable id), the version or `-`, the state
  (`enabled`, `disabled`, `shadowed`, `rejected`), the origin of the folder
  (`plugin-path <n>`, `env <n>`, `user`, `system`) and the reason; the warnings
  follow, indented.
* `== plugin` — `action`, `result`, a `meta:` line per declared metainformation key
  (`set <key> <value>`, `kept <key> <present value>`, `skipped <key>` for a document
  without a state machine or a read-only one), `state` (`done`, `failed`), `exit` (the plugin's
  exit code, `-` when it never ran), then by the result: `changes: yes|no` for
  `replace`, `tab: <index>` for `new-document`, the `files:` block (`new` or
  `changed` and the path under the outdir) for `files`, `tab: <index>` of the first
  document opened and the `open:` block (`<tab> <path>`, or `- <path>: <reason>`, the
  path as `<outdir>/<path>` under the outdir) for `open`; `error: <reason>` for a
  failed run; the `stdout:` block, each line indented, when there is stdout. A path
  of the run directory, the plugin directory or the document directory is printed
  as `<rundir>`, `<plugin_dir>` or `<document_dir>`.
* `== diagnostics` — the `count`, then one line per finding: the severity, the rule
  or `-`, the element or `-` with `(absent)` when the document has no such element,
  the `line` when given, and the message.

The plugin layer (`plugin-<case>`) runs the example plugins of
`tests/plugins/<set>/<id>/` (the sets `main`, `rejected`, `shadow`, `session`, `conditions`, `git`,
`modes`, `lang`; the data in
`tests/plugins/data/`). They drive one small test helper (`tests/plugin-helper/`,
plain C++ with no dependencies) whose arguments are a list of operations, so the
cases need no interpreter. Its `session <file>` operation is a session plugin answering
from the file: a turn `on <method>` (`control:<command>`, `reply` for the answers) lists
what the k-th such message gets back — `result`, `error`, `send`, `ask`, `print`, `exit`.
CMake mirrors the sets into the build tree next to the helper on every configure (a fixture
renamed or removed in the sources doesn't linger there); the descriptors call it
as `${plugin_dir}/../../bin/plugin-helper`. The settings are isolated (`CYBERIADA_PRO_CONFIG_HOME`, `CYBERIADA_PRO_DATA_HOME`, which work on
Windows too; `XDG_CONFIG_HOME`, `XDG_DATA_HOME` as well) and
`CYBERIADA_PRO_PLUGIN_PATH` is empty, so only `--plugin-path` folders are seen. The
cases compare the dump with `good/plugin-<case>-output.txt` and the saved document
with `good/plugin-<case>-output.graphml`; a case that must not leak a secret checks
that the output does not contain it.

### Git

The git verbs (`EDIT-GIT-21`, `docs/GIT.md`) run on repositories the case runner
(`cmake/RunBatchTest.cmake`) makes in its work folder before the editor starts: a `git
init`, the files copied from `tests/diagrams/` and `tests/texts/`, the commits of the case.
The cases isolate git as they isolate the settings: `GIT_CONFIG_GLOBAL` and
`GIT_CONFIG_SYSTEM` name empty files, `HOME` is the work folder, and `GIT_AUTHOR_DATE`,
`GIT_COMMITTER_DATE`, the author and the committer are fixed, so the hashes in
`--dump-repository` and `--dump-history` are the same on every machine; `GIT_CEILING_DIRECTORIES` keeps git from the work tree the build folder lies
in. The setup of a case (`scripts/git-<case>.setup`) is a step a line: `git <args>` (`git!`
when it may fail, a merge stopped on a conflict), `copy <tests file> <file>`, `stamp <tests
file> <file>` (a copy with the hash of the commit for `@HEAD@`), `write <file> <text>`, `remove <file>`; `remote` makes a bare repository beside the work folder
(`<work>.remote`) and adds it as `origin`, and `other <step>` runs a step in a second clone of
it (`<work>.other`, cloned at its first step) — another user committing and pushing — so the
remotes and the merge (`EDIT-GIT-24..31`) are tested without a network. The git cases are
added only when the configure finds git 2.23 or later. They compare `== tabs`, `== repository` and `== history` with
`good/git-<case>-output.txt`, a commit hash masked as the bytes of the test files differ on
Windows. The cases of the recordings (`scripts/record-<case>.setup`) are such repositories of
`tests/projects/records/`; the plugin of `tests/plugins/records/` brings their platform and answers the
session from the file `run.session` or `device.session` of the repository, so no simulator and no board is
needed. `CYBERIADA_RECORD_TIME`, seconds since 1970, is the clock of a recording, with `TZ=UTC0`: the ids
and the times are the same on every run.
The batch disk cases (`EDIT-DOC-18`) change the files under
the open tabs by the git verbs of the script — a switch, a discard; a file changed by another
program while the editor runs is an `l4-git` case.

## Edit scripts

`--batch <file.graphml> --script <file> [--dump] [--save <out.graphml>]` runs
the edit commands against the loaded document, then dumps and/or saves it.
The order is fixed: edits, dump, save — saving rewrites the in-memory file
path, so a dump after a save would embed a build-directory path.

One command per line; `#` starts a comment; tokens are whitespace-separated
and the trailing text field (name, body, action text) takes the rest of the
line; inside it the escape `\n` embeds a newline and `\\` a backslash, so
multi-line behaviours and comment bodies stay expressible. The commands map
1:1 to the model mutators:

| command | effect |
|---|---|
| `new-sm [x y w h] <name>` | create a state machine (rect optional) |
| `new-state <parent> [x y w h] <name>` | create a state (rect optional) |
| `new-initial <parent> [x y]` | create an initial pseudostate |
| `new-final <parent> [x y]` | create a final state |
| `collapse <id>` / `expand <id>` | hide or show the nested elements of a composite state (`EDIT-COLL-9`) |
| `new-comment <parent> <body>` | create a comment |
| `new-formal-comment <parent> <body>` | create a formal (machine-readable) comment |
| `new-choice <parent> [x y w h]` | create a choice pseudostate (rect optional) |
| `new-terminate <parent> [x y]` | create a terminate pseudostate |
| `new-transition <sm> <src> <tgt> [action]` | create an external transition; the trailing text is a bare trigger or the full action notation |
| `rename <id> <title>` | change the element title |
| `move <id> x y [w h]` | update point (2 args) or rect (4 args) geometry |
| `center <id> h\|v` | center the element in its parent horizontally (`h`) or vertically (`v`), as the toolbar actions do (`EDIT-TOOL-18`); refused on the top level |
| `reparent <id> <new-parent-id>` | move the element to another parent |
| `delete <id>` | delete the element with its children |
| `new-action <id> <action-text>` | add a state action, or set the action of a transition that has none |
| `update-action <id> <i> <action-text>` | update state action `<i>`, or the transition action (`<i>` = 0) |
| `delete-action <id> <i>` | erase state action `<i>`, or clear the transition action |
| `update-comment <id> <body>` | replace the comment body |
| `update-meta <parameter> <value>` | set a document metainformation parameter |
| `update-id <id> <new-id>` | change the element id |
| `polyline <id> [x y ...]` | replace the transition polyline (no points clear it) |
| `label <id> [x y]` | pin the transition label point (no coordinates reset it to auto-placement) |
| `new-subject <comment> <target> [at sx sy [tx ty]] [name\|data <fragment>]` | link the comment to an element; `at` stores the ends (the source from the comment centre, the target from the target centre, from the centre of its source on a transition); refused by `EDIT-STRUCT-12` |
| `subject-points <comment> <i> [sx sy [tx ty]]` | set the source (and the target) point of subject `<i>`; no numbers clear both; a fragment takes no target point |
| `subject-polyline <comment> <i> [x y ...]` | replace the bends of subject `<i>` (from the comment centre); none clears them |
| `retarget-subject <comment> <i> <target> [name\|data <fragment>]` | point subject `<i>` at a new target, type or fragment: a new target gets a new id and drops the target point; refused by `EDIT-STRUCT-12` |
| `delete-subject <comment> <i>` | remove subject `<i>` (0-based) |
| `undo` / `redo` | undo or redo one step (every other command is one step) |

The mouse gestures go through the same script. A gesture is delivered to the
scene as a view would send it - the left button at scene coordinates - so it
takes the path of the GUI: the item handlers, the tools, the border zones.

| command | effect |
|---|---|
| `press x y [ctrl\|shift\|alt ...]` | press the left button at the scene point, with the modifiers |
| `drag x y` | move the pointer with the button pressed |
| `release x y` | release the button |
| `click x y [mods]` | press and release at one point |
| `double-click x y [mods]` | double click at the point as the GUI does: press, release, double click, release; the first click is not repeated when the command before is a click (or a `press`/`release`) at that point, the form the gesture log records |
| `tool <name>` | select the scene tool: `select`, `pan`, `zoom`, `transition`, or a creation tool (`new-sm`, `new-state`, `new-initial`, `new-final`, `new-choice`, `new-terminate`, `new-comment`, `new-formal-comment`). The rect tools (`new-sm`, `new-state`) create from a drawn `press`/`drag`/`release` (a plain click uses a default size); the placement tools create on a click; every creation tool reverts to `select` afterwards |
| `delete-selected` | delete the selected element through the window action |
| `copy` / `cut` | copy or cut the selected element to the clipboard (a state copies its subtree; a state machine is not copyable) |
| `paste` | paste the clipboard element as a sibling of the original, with a fresh id, a unique name and a +20 geometry offset |
| `type <text>` | type the text into the text being edited, key by key (`\n` is Return) |
| `key <name> [mods]` | one key: return, escape, tab, backspace, delete, left, right, up, down, home, end, space, or a character |
| `select-all` | select the whole editable text (Ctrl+A) |
| `commit` | end the edit: the focus-out writes the text to the model |
| `edit <id> <role> [<i>]` | open the inline editor of a canvas text (role `title`, `action <i>`, `label`, `body`) and leave it open for the keystroke verbs |
| `edit-text <id> <role> [<i>] <text>` | open the editor, replace the editable text and commit, in one line (the `entry / ` prefix of an action and a transition label are re-parsed) |
| `comment-selection [<comment>]` | *Comment the Selection* of the text being edited (`EDIT-TOOL-17`): link the comment, or a new one placed beside the element, to the selected fragment; refused outside one field |

The document verbs work the tab line of the window as the GUI does
(`EDIT-DOC-9`); they open no undo step, and the commands after them address the
newly active document:

| command | effect |
|---|---|
| `open <file> [reconstruct] [reconstruct-sm] [strict]` | load the file: an open file activates its tab, a clean untitled active document takes it, anything else gets a new tab |
| `new-document` | a new untitled document in a new tab |
| `switch <index\|title>` | activate the tab by its 0-based index or its title |
| `close [index\|title] [discard]` | close the active (or the named) tab; a modified document is refused without `discard`; the last tab gives way to a fresh untitled one |
| `save [<file>]` | Save, or Save As the file with the defaults of the dialog (`EDIT-DOC-11`); an unmodified tab with a file writes nothing; an untitled tab without a file, a read-only one and a diff tab are refused |

The setting verbs change the run, not a document, and open no undo step
(`EDIT-TOOL-14`):

| command | effect |
|---|---|
| `snap on\|off` | turn snap-to-grid on or off for the following gestures |
| `grid <n>` | set the grid spacing |
| `render-markdown on\|off` | draw the Markdown comment bodies rendered or as their source (`EDIT-TEXT-14`) |
| `preview on\|off` | View > Preview for the run: a writable Markdown tab shows its source beside its rendered page, and the dump of the text adds `preview: yes` (`EDIT-MD-11`) |
| `text-width <n>` | the text width of the fill for the run, 20..200 (`EDIT-MD-22`) |
| `indent-width <n>` | the indent width for the run, 1..8 (`EDIT-INDENT-7`) |
| `indent-with spaces\|tabs` | the form of the indents for the run (`EDIT-INDENT-4`) |

The Markdown verbs act on the active Markdown tab (the inserts and the update on one with a
file, the formula verbs on an untitled one too, the fill verbs on a Plain text tab too, the indent verbs on any text tab) and open no diagram undo step;
the text takes one step of its own (`EDIT-MD-12`); another tab, a read-only or an untitled one
is a script error:

| command | effect |
|---|---|
| `insert-image <file> [crop <x>,<y>,<w>,<h>] [rotate 90\|180\|270] [width <px>] [to <dir>] [line <n>] [<alt>]` | Insert Image: the file (relative to the working directory) linked in place, copied or edited into `images/` or the folder, before line n or at the end; a clash keeps both (`EDIT-MD-2/3`) |
| `insert-diagram <graphml> [to <dir>] [line <n>] [<alt>]` | Insert Diagram: the diagram copied into `diagrams/` or the folder when it lies outside, its svg written beside it in the `--font` family (the bundled one without it), `[![alt](svg)](graphml)` inserted; the alt is the document name, else the first machine's title (`EDIT-MD-5`) |
| `update-diagram-images [all]` | Update Diagram Images: prints `== update` and `<line> updated <svg>`, `<line> failed <svg>: <reason>` or `none` (`EDIT-MD-7`) |
| `insert-link <target> [line <n>] [<text>]` | Insert Link as a paragraph of its own: the target written as given, relative to the text; a missing file or an anchor no heading has (of the file's open tab, else of the file) is refused; the text is the heading title, the file name or the address unless given (`EDIT-MD-9`) |
| `insert-formula [display] [line <n>] <tex>` | Insert Formula as a paragraph of its own, before line n or at the end: `$tex$` or `$$tex$$`, the TeX the rest of the line as written, without the `\n` escape (`EDIT-MD-24/26`) |
| `edit-formula <line> <column> [inline\|display] <tex>` | Edit Formula: the formula holding the character at line:column replaced, its kind kept unless given; none there is refused (`EDIT-MD-25/26`) |
| `check` | Check of the text, read-only and untitled ones too: prints `== check` and `<line>:<column> <message>` per broken link or `none` (`EDIT-MD-8`) |
| `fill-paragraph [line <n>\|lines <n>-<m>\|all]` | Fill Paragraph of a Markdown or a Plain text tab: the unit of the cursor, of line `n`, of the lines `n` to `m`, or every unit, one undo step; a line the text has not is refused (`EDIT-MD-20`) |
| `unfill-paragraph [line <n>\|lines <n>-<m>\|all]` | Unfill Paragraph, the same units joined into one line each (`EDIT-MD-20`) |
| `indent-region [line <n>\|lines <n>-<m>]` | Indent Region of a tab of a language with indent rules: the lines, the whole text without an argument, one undo step; in a Markdown tab the lines of its code blocks of such a language (`EDIT-INDENT-10`); a Plain text tab or a language without rules is refused (`EDIT-INDENT-6/9`) |
| `untabify [line <n>\|lines <n>-<m>]` | Convert Tabs to Spaces of a text tab: the lines, the whole text without an argument (`EDIT-INDENT-6/9`) |

With snap on the gestures snap as in the GUI: the nodes by their corner, an
endpoint along the straight edge it lands on (`EDIT-EDGE-15`), a polyline point
and a placed self-loop to the grid (`EDIT-EDGE-16`); an `alt` modifier on the
press suspends it for the gesture. The model verbs (`move`, `polyline`, `label`)
always take their coordinates as given. `l2-snap-transition` snaps the gestures,
`l2-snap-alt` repeats them with `alt`, and `l2-snap-default` repeats them with
no setting verb under a settings profile with snap on: it owns no good file and
must give the `snap-alt` one.

A transition polyline is edited by gesture: click the transition to select it and
show its point dots, then drag a segment to add a point, drag a point dot to move
it, double-click a point dot or click it and press `key delete` to remove it (the
delete key on a focused point dot mirrors the context menu), or drag an endpoint dot
to move or reattach it. The `key` verb reaches whatever holds the scene focus, a text
editor or a point dot.

A gesture is one undo step opened by the press and closed by the release, as
in the GUI, so `press`, `drag`, `release`, `click`, `double-click` and `tool`
open no script-level step; `delete-selected` is one step like the model
commands. The text verbs edit the texts on the canvas the way a user does: a
double click on a text under the select tool opens its inline editor, `type`
and `key` reach it through the scene as a keyboard would, `commit` ends the
edit and the owner writes the text to the model (a title renames, an action
updates its behaviour, a label re-parses its action, a comment its body). They
need `--text`: with the text hidden the items are not on the canvas and
`edit-text` fails with a script error. A refused title (empty or taken) is
reported on stderr in batch mode and the old title restored, where the GUI
shows a warning. The first gesture activates the scene. A `drag` or `release`
without a press, a `press` while the button is pressed and a script ending
with the button pressed are script errors (exit code 4); `delete-selected`
with nothing selected is one as well. The gesture case (`l2-gestures`) drags
a state by its body, resizes another from its border, draws a loop under
the transition tool (the first drag starts the loop on the pressed state, on
the side nearest the press, the following drags move its target end) and deletes the moved state after
a click; its
undo case (`undo-gestures-undo`) undoes the four steps and must reproduce the
untouched dump.

The action text uses the CyberiadaML notation: `entry/ behaviour`,
`exit/ behaviour` or `TRIGGER [guard]/ behaviour`; on a transition the trigger
may be empty (`/ behaviour`, the initial or completion transition). State
actions are addressed
by their 0-based position in the state's action list; a transition holds a
single action addressed as index 0 - `new-action` only sets it while the
transition has none, `delete-action` clears it. Guards are not allowed for
entry/exit activities and a state reaction requires a trigger; the
violations are reported with specific messages before the model is touched.

A comment subject links a comment (formal or informal) to an element: the
bare `new-subject` form makes an element-type subject; `name`/`data` with a
fragment reference a part of the target's title or body (a transition has no
title: both kinds look into its label). The target is an element of the
comment's machine except the machine itself and the comment, and a fragment
lies inside one field of the target's text - the name, an event, a guard, a
behaviour or a body (`EDIT-STRUCT-12`); a refused subject fails the command.
A text edit that removes a fragment turns its subject into an element one
(`EDIT-STRUCT-13`). Subjects are addressed by their 0-based position in the comment's
subject list. The points are in the model frame (Qt): the source point and
the bends from the comment centre, the target point from the target centre or,
on a transition, from the centre of its source (PNST 1044 9.1.1). Deleting
an element also removes every subject referencing it or its children, so
the document never keeps dangling subject links.

`update-meta` addresses the document, not an element. The optional standard
parameters accept only their standard values (`transitionOrder`:
`actionFirst` / `exitFirst`, the legacy `transitionFirst` is accepted as
well; `eventPropagation`: `propagate` / `block`) plus `none`, which removes
the parameter from the document; any other parameter is a free-form string,
replaced in place or appended. The change is written
both to the decoded metainformation and to the serialized `nMeta` comment.
`update-id` also rewrites the transition source/target references to the
renamed element, so the saved document stays consistent. A choice pseudostate
is moved by its rect, so `move` requires the `<x y w h>` form for it.

`new-sm` addresses the document too: it creates a state machine, so a session
started from scratch (where the GUI auto-creates the machine on the first
element) is replayable. `label` pins the auto-placed transition label to a
point; without coordinates it clears the pin and the label returns to its
automatic position.

Element ids of created elements are generated by the library and are
deterministic (`n0`, `n1`, nested `parent::nK`, transitions `src-tgt`), so
scripted results are reproducible. Errors are reported to stderr with the
script line number and the run exits with code 4. The script runs with the
scene connected to the model, so the dump shows the scene the live
synchronization built.

Saving uses the CyberiadaML-1.0 format with rounded geometry, keeping the
written floats stable for the good files, and declares the geometry the editor
writes in the metainformation (`geometry/ full`, or `none` when the geometry
is skipped) - the standard resolves the geometry mode from that parameter. The test runner also re-opens every
saved document, so each L2 case doubles as a write-read round-trip check.

A document file is required, except with `--script`: a `--batch --script <file>`
with no document runs against an empty in-memory document, so a recorded
from-scratch session (whose first verb is `new-sm`) replays as a test.

## Session logging

The editor can record a live session as an edit script in this very language,
so a real bug - a segfault above all - becomes a replayable test. `View ->
Запись сессии` toggles it (off by default, persisted like the grid option);
`--batch` forces it off so a replayed test is never re-logged. Enabling it opens
a session folder (`CYBERIADA_SESSION_LOG_DIR`, else the per-user application
data location) holding:

- `start.graphml` - the document as it stood when logging began. A from-scratch
  launch has no document, so no snapshot is written and the session replays with
  no start document.
- `session.script` - a header (`# <app> <version> rev <sha>`), the document line
  (`# document start.graphml` or `# document (empty)`), a `# start <ISO>` line,
  the `grid`/`snap` lines of a non-default snap state, the recorded verbs (a
  snap toggle or a spacing change among them), and a `# exit <ISO>` line on a
  clean quit. A crash never
  writes the exit line, so a `# start` with no `# exit` is the crash marker.

The recording is hybrid. Raw mouse input is logged as the gesture verbs
(`press`/`drag`/`release`/`double-click`, the pointer moves decimated; `tool`
from the toolbar); menu, dialog and property edits are logged as the semantic
model verbs (`new-sm`, `new-state`, `move`, `rename`, `reparent`, `delete`,
`label`, `new-action`, `undo`/`redo`, ...). A model edit driven by a mouse
gesture is suppressed while the gesture is in flight and recorded once as the
gesture, so a replayed session never applies it twice. To replay a folder:
`CyberiadaPro --batch --script <dir>/session.script <dir>/start.graphml`
(drop the file for a from-scratch session).

A plugin run is not a script verb: the log writes it as the comment
`# plugin <id>:<action>`, and after a `replace` or `new-document` result it ends the
session and starts a new one from the new document, so every session stays
replayable (`EDIT-PLUG-29`).

## Rendering and image comparison

`--batch <file.graphml> [--script <file>] --export <out.png>` renders the
scene offscreen into an image file: 1:1 scene units to pixels, white
background, the selection cleared first. The picture covers the visible
diagram with the scene margin around it, whatever the scene rect of the
loaded document was, so the elements an edit script added are in it. An exported image is the diagram
alone: the grid and the service objects (the region borders and the
coordinate origins) belong to editing and are forced off for the render, so
`--service` and the stored grid preference make no difference to a saved
image. There is no cosmetic scene frame: the editor draws no boundary
rectangle and the grid fills the whole edit area; a diagram boundary is the
optional state machine border (the standard `dGeometry` rect of the `<graph>`),
an ordinary element the user adds through the New State Machine action and
resizes or removes like any other.

`--compare <a.png> <b.png> [--epsilon <0-255>] [--max-diff <fraction>]`
compares two images and exits: a pixel differs when any channel delta exceeds
`--epsilon` (default 8); the images match when the differing pixel fraction
is not above `--max-diff` (default 0 - strict, since pinned-font renders are
reproducible; loosen per invocation when comparing across Qt versions). The
statistics are printed to stderr; exit code 0 on match, 5 on mismatch.

The tests render with `--no-text` (see the batch mode contract), so the
reference images are text-free and identical across machines and Qt versions.
The application still pins the bundled Cyberiada Mono (`fonts/*.ttf`, a
renamed DejaVu Sans Mono - see `fonts/LICENSE`) as the default font at
startup for the GUI and manual exports (the font dialog overrides it
interactively).

## Text metrics

The text of an element is drawn in the font of its role - the state header, the
state body, the transition label and the comment have separate point sizes, set
in the Text tab of the preferences. The header is bold and the formal comment
keeps the bundled monospace family whatever the shared family is; both are fixed
properties of the role, not settings.

The glyphs are never compared. Their rasterization follows the freetype build,
the hinting and the antialiasing of the machine, so a reference image with text
would only match where it was made. The metrics are another matter: with the
bundled font pinned at startup, the point size converted to pixels inside the
font manager (a point is 1/72 inch at the fixed 96 dpi of the diagram plane -
the screen dpi and the scaling environment of the machine play no part) and
the hinting turned off (`QFont::PreferNoHinting`), the advance and the line
height come from the font file alone. The same conversion makes the exported
SVG carry the true pixel size of the drawn text. The bundled family
name is unique on purpose: a font requested by an ambiguous name (the former
`Courier`) is silently shadowed by a same-named system family with more real
faces, and the metrics then follow the machine again. A text case therefore
compares the `--dump-text` section, and the `l4-text` in-process test compares
the relations - a larger header is taller, the other roles do not move, the
region follows - rather than absolute values.

## Dump format

`--batch <file.graphml> --dump` prints the canonical dump on stdout in two
sections:

* `== document` — the loaded `Cyberiada::LocalDocument` streamed through the
  libcyberiadamlpp `operator<<`, verbatim: same format and determinism
  guarantees as that library's own test outputs;
* `== scene` — the scene items walked in document order, one line per item,
  indented by nesting depth:
  `Simple State: {id: 'n0::n1', pos: (x; y), rect: (x; y; w; h)}`.
  The element type names come from the model (the Qt item type collapses
  composite/simple states and the vertex kinds); coordinates are printed with
  a fixed 2-decimal format; elements without a scene item are skipped, so the
  dump records what the scene actually builds. Every element is drawn except
  a formal comment without geometry (the document metainformation node): a
  choice gets a diamond and an informal comment without geometry gets a
  default sized item, both centred on the parent origin. The drawn links of a
  comment follow its line as `Subject Link: {index: i, target: 'id', from:
  (x; y), to: (x; y)}` - the subject index, the target and the scene ends; a
  link is drawn only while the comment has geometry and its target is drawn,
  and a link to a transition ends on its path off the arrow and the shown
  label (the cases run with `--no-text`, so the label is hidden). A fragment
  link adds `fragment: '<text>'` (`\n`, `\\` and `\'` escaped) and, while the
  fragment is drawn (`EDIT-EDGE-21`), `underline: [(x1; y; x2), ...]`, one
  segment per underlined line in the target's frame, the end lying at the
  middle of the first one. A transition
  follows its polyline point by point, a self-transition included; a loop
  without a polyline follows its default route outside the state
  (`EDIT-EDGE-22`), which the document does not store. An endpoint without a stored point is
  attached to the node border toward the other end (a vertex at its
  centre), as the library's reconstruction would place it, so the rect of
  such a transition is border-based while the document keeps no point.
  The children of a state machine without a rect carry global coordinates
  (7.2.1): the state machine item sits at the origin and its rect is the
  union of its content, in the scene as in the saved file.

The L1 tests run the editor with `tests/` as the working directory and a
relative input path, so the `file:` field of the document dump stays
machine-independent. All batch output is locale-independent: the dump uses
locale-agnostic number formatting and the application forces `LC_NUMERIC` to
`C` (the graphml writer would otherwise follow the user's locale and print
decimal commas). The dumps are produced with `--no-text`, so no text metric
reaches the good files and they are valid across machines and Qt versions. The
text cases are the exception and add `--text`: they compare the metrics, which
the pinned font, the pinned dpi and the disabled hinting keep machine-
independent (see the text metrics section).

## Test suite layout

```
tests/
  CMakeLists.txt        the ctest cases (L0 smoke + L1 dump per diagram)
  cmake/RunBatchTest.cmake   runs the batch mode, checks the exit code and
                             compares the dump with the good file
  diagrams/*.graphml    input documents (see below)
  scripts/<case>.script      edit scripts for the L2 cases
  good/<name>-output.txt     reviewed good files for the L1/L2 dumps
  good/<name>-text-output.txt  reviewed good files for the text metrics
  good/<name>-stack-output.txt reviewed good files for the undo stack dumps
  good/tabs-<name>-output.txt  reviewed good files for the tabs dumps (scripts/tabs-<name>.script)
  good/<case>-output.graphml reviewed good files for the L2 saved documents
  good/<name>-reconstruct[-sm]-output.txt      reviewed good files for the reconstruction dumps
  good/<name>-reconstruct[-sm]-output.graphml  reviewed good files for the reconstructed documents
  good/<name>-render.png     reviewed good images for the L3 renders
  good/<name>-render.svg     reviewed good files for the vector renders
  good/<name>-inspect-render.png  reviewed good images for the inspect renders
  good/<name>-<format>-output.graphml  reviewed good files for the saved formats
  good/plugin-<case>-output.{txt,graphml}  reviewed good files for the plugin cases
  scripts/plugin-<case>.script  edit scripts run before a plugin case
  plugin-helper/plugin_helper.cpp  the test helper the example plugins run
  plugins/<set>/<id>/plugin.json   the example plugins (sets main, rejected, shadow)
  plugins/data/         the parameter files of the plugin cases
  elements/broken/      the broken element definitions, one or more per rule (elements-broken)
  elements/project/     a project whose elements/ overrides a shipped definition
  good/elements-<case>-output.txt  reviewed good files for the element library dumps
  regen-good.sh         regenerates the good files and shows the diff
run-tests.sh            build-and-run wrapper: ctest --output-on-failure
```

Diagram conventions:

* positive diagrams are valid CyberiadaML-1.0 documents named by their purpose
  (`hierarchy.graphml`, `two-sms.graphml`, ...); most originate from the
  libcyberiadamlpp and hsm-console-viewer test corpora;
* negative diagrams are named `broken-<reason>.graphml` and must fail with
  exit code 2;
* the L2 case name and the diagram name must differ: both tiers write
  `good/<name>-output.txt`, so equal names would share one good file;
* good files follow the sibling-library convention:
  `good/<name>-output.txt` (canonical dump) and, for the L2 cases,
  `good/<case>-output.graphml` (saved document);
* a case may name the `EDITOR-SPEC` requirement it exercises (`EDIT-<AREA>-<n>`),
  so a failure names both the layer and the requirement it broke.

The scene is exported to the vector formats as well: `--export <file>.svg`
writes it through `QSvgGenerator` and `--export <file>.pdf` through
`QPdfWriter`, both by the same `scene->render()` call as the raster formats, so
the picture is identical. The `viewBox` of the svg and the `MediaBox` of the
pdf repeat the scene rect one unit per point. The svg cases
(`l3-svg-<diagram>`) compare the result **byte by byte** with
`good/<diagram>-render.svg`: the generator embeds no timestamp, and the export
sets the bundled font on the painter, without which the generator would stamp
the machine's default font family into every group element - even with no text
at all - and the good file would only match on the machine that made it. The
pdf case (`l3-pdf-<diagram>`) only checks
the shape of the file, because a pdf carries its creation date. Both are
produced under `--no-text`, so the good svg files contain no `<text>` element
at all: with the text shown an svg names the bundled font and renders
font-dependently elsewhere, unlike the raster exports.

`--svg-metadata` records the source diagram in the svg (`EDIT-IO-8`). `export-svg-metadata`
exports a copy of `geometry.graphml` beside itself in a fresh work dir and checks the parts
of the file (`IMAGE_CONTAINS`): the title, the description, the relative `dc:source`, the
format, the digest prefix and the namespace; the digest itself follows the line ends of the
checkout, so no good file holds it. `export-svg-metadata-modified-reject` (a script edits the
diagram) and `-png-reject` are usage errors (exit 1); the plain `l3-svg-*` goods stay byte
for byte.

The save format cases write the same diagram in every writable format:
`save-<format>-<diagram>` compares the result with
`good/<diagram>-<format>-output.graphml` and re-opens it, and
`save-reject-<format>-<diagram>` requires exit code 3 for a document the format
cannot express.

The inspection cases run the same diagrams with `--inspect`:
`inspect-render-<diagram>` compares the read-only render with
`good/<diagram>-inspect-render.png` (the service objects are off in an export,
so the image shows the inspected layout alone), and `inspect-reject-<case>` runs an
existing L2 script and requires exit code 4 - the refused mutation is reported
as a script error.

Good files are reference data: they are never regenerated from the
implementation just to make a failing test pass; any change to a good file is a
deliberate, reviewed part of a change.

## Measuring the speed

The tests count the costly steps (the routings of `EDIT-ARCH-22`) and measure no time: a clock
fails on a busy machine. To find what is slow:

1. **In the window**, the milliseconds of every step of an edit and of every repaint of the canvas:

   ```
   QT_LOGGING_RULES="cyberiada.timing.debug=true" CyberiadaPro file.graphml
   ```

2. **In batch**, the same edit many times; the growth of the time with the number of the edits is
   the cost of one, without the start:

   ```
   for i in $(seq 1 20); do echo "move R1 100 $((400 + i))"; done > edits.script
   time CyberiadaPro --batch --script edits.script file.graphml
   ```

3. **The function that takes it**, from a build with the symbols (`Debug` or `RelWithDebInfo`):

   ```
   valgrind --tool=callgrind --callgrind-out-file=edits.callgrind \
       CyberiadaPro --batch --script edits.script file.graphml
   callgrind_annotate --inclusive=yes edits.callgrind | head -60
   ```

Compare the times of one build type only: `Debug` is not optimised.

## Running

```
mkdir build && cd build && cmake .. && make
cd .. && ./run-tests.sh          # or: cd build && ctest --output-on-failure
```

The unattended run of the whole suite - the stack update, an out-of-tree build,
every tier with the polygon one and the polygon producers - is
`tests/nightly/run-nightly.sh` (`docs/NIGHTLY.md`).

Every case carries the layer and the area labels of the matrix above (and the
font-sensitive ones a third, `host:render`, below), so a column or a row runs
alone while the nightly still runs them all:

```
ctest -L area:arch       # every layer of the architecture surface
ctest -L layer:l4        # the in-process tests of every area
ctest -L area:arch -L layer:l4   # their intersection
ctest -LE host:render    # the font-independent cases (what macOS runs)
ctest --print-labels     # the labels in use
```

The labels are `layer:<l0|l1|l2|l3|l4|text|reconstruct|undo|plugin>` and
`area:<arch|data|record|git|assistant|plugin|project|check|sync|markdown|mode|indent|keys|color|find|diff|doc|io|inspect|model|scene|text|core>`;
they are derived from the test name (the layer prefix and the subsystem token it
already carries) by a central pass at the end of `tests/CMakeLists.txt`, so a new
case is labelled with no extra line - a name of no known subsystem gets `area:core`.

A third label, `host:render`, marks the cases that cannot hold against the
goldens on a host with another font rasterizer: the image renders (L3, the
architecture renders, `inspect-render`), the text-metrics dumps (the `text`
layer, the shown-text L2 cases), and every dump whose `== scene` carries an
off-grid, font-metric coordinate (the whole architecture surface, where a block
is sized to its label, and the transition-label, comment-subject and submachine
cases). It is set by `_cyb_mark_render`, which reads the case's own good file -
an image, a run shown with text, or a scene coordinate off the `.00`/`.50` grid
- so it stays correct as the goldens change; every dump/render family passes its
good file through it. `ctest -LE host:render` then runs the font-independent
remainder - exit codes, structure, round-trips, the model contract - on any
platform. This is how the macOS build tests the editor (`packaging/build-macos.sh`):
the Mac's CoreText metrics differ from the Linux FreeType goldens, so the
`host:render` cases are left out and the rest - far more than the old L0-only
smoke - still runs. Baking a macOS golden set for the `host:render` cases is a
separate, on-the-Mac task; the L4 binary is not split by label, so a font-metric
assertion inside it needs a `Q_OS_MAC` guard instead.

### The development loop

Run the subset the change touches; keep the whole suite for the gate. The labels
make the selection direct:

* a change inside one leaf subsystem - architecture, data, markdown, git, plugins,
  project, sync, indent, ... - runs that column while you iterate
  (`ctest -L area:<name>`), with `-L layer:l4` added when you change the in-process
  behaviour (the l4 tests share one binary, so that layer rebuilds one executable);
* a change to shared or foundational code - the model, the undo stack, the scene
  and its items, the dump, `batch_driver`, the window, the settings - feeds every
  area, so a column is not enough: run the whole suite, or at least `-L area:core`
  with the dependents you can name;
* a change to the harness alone (`tests/CMakeLists.txt`, the l4 runner) runs
  `-L layer:l4` and a couple of batch cases.

Before a commit run the touched area(s) with `layer:l4`, and the whole suite when
shared code was touched. The `area:` label is a name proxy, not a dependency graph,
so when a leaf file reaches into the core, widen the run; the nightly runs
everything regardless.

### The build-script gate

The packaging scripts are outside ctest; a release builds **and** tests each
target, each on the host it needs:

* Linux deb - `packaging/build-linux-docker.sh`, then `packaging/test-linux-docker.sh`
  (`linux-docker/package-tests.sh` installs the deb in the image and runs the
  suite); needs Docker.
* Windows installer - `packaging/build-windows-installer.sh` with
  `windows-installer/make-installer.sh` and `windows-installer/cyberiada-pro.nsi`
  build `setup.exe` on Linux; check the payload (the Python/pydantic version guards,
  `cybparser.exe`, the bundled plugins). A smoke build belongs in CI whenever
  `packaging/` changes.
* Windows MSVC build and tests - `packaging/build-toolchain.bat`,
  `tests/windows/run-batch-tests.bat`, `tests/windows/debug-l4.bat`; a Windows host.
* Windows via Docker - `packaging/build-windows-docker.sh`
  (`windows-docker/cross-build.sh`).
* macOS dmg - `packaging/build-macos.sh` (`macos/make-icns.sh`); the Mac only.

At every run ctest first prints the commit under test (hash, branch, subject
and a local-changes marker, via `tests/cmake/PrintRevision.cmake`), so a saved
test log identifies the exact version it exercised.

Each test carries its full environment, baked in at configure time: the
offscreen platform, hermetic preferences and user plugins inside the build directory
(`CYBERIADA_PRO_CONFIG_HOME` and `CYBERIADA_PRO_DATA_HOME`, `EDIT-UI-7`: the registry and
`%APPDATA%` of Windows take no `XDG_*` variable), a private fontconfig
(`FONTCONFIG_FILE` generated from `tests/fonts.conf.in`) that exposes only the bundled
`fonts/` directory, so no system font ever enters a match (on Windows `QT_QPA_FONTDIR`
names the same folder), and the library/plugin paths of the Qt actually found by
CMake. Plain `ctest`
therefore works even when Qt lives outside the system paths (RUNPATH alone is
not enough there: it does not cover the transitive Qt dependencies nor the
dlopen'ed platform plugin). With a relocated Qt the *build* still needs
`LD_LIBRARY_PATH` pointing at its libraries, since the moc/uic code
generators run during compilation.

On Windows (the MSVC build of `packaging\build-toolchain.bat`) one L4 test runs under a
debugger with the same environment through `tests\windows\debug-l4.bat <test> [function]
[--build] [--cdb]`: `--build` makes it RelWithDebInfo (with symbols), `--cdb` writes the
call stack of every C++ exception to `build-win\tests\l4-<test>-exceptions.log`, and
without it Visual Studio opens the test (`devenv /debugexe`). The prefix, vcpkg and Qt
folders come from `build-win\CMakeCache.txt`, as the build used them.
