# LEARNING.md — surr knowledge base

Everything that already cost time to find out in this project. **Scan this index
before investigating from scratch** and open only the topics tied to what you
are going to touch. Each topic lives in `docs/learning/<category>-<slug>.md`,
with date, evidence and reason. Raw, reproducible measurement (command + output)
goes in `docs/ENVIRONMENT-FINDINGS.md`; the lesson goes here.

How to record and maintain: the "Learning" section of `AGENTS.md`. Entries are
written in English (they were pt-BR until 2026-12-06).

## Bugs and fixes

- [At boot, surr starts before the portal and builds the sessions twice](docs/learning/bug-boot-duplicate-sessions.md) — the watcher mistakes the portal's debut for a restart; at boot it duplicated the sessions.
- [The settings window never saved anything to disk](docs/learning/bug-settings-never-saved.md) — with no save button, nothing reached the `surrrc`; the draft with OK/Apply/Cancel was born.
- [The window inherited layer-shell from the environment](docs/learning/bug-layer-shell-inherited-from-environment.md) — `useLayerShell()` is an environment variable that `QProcess` passes down; `--settings` does `qunsetenv`.
- [The key saved in the window did not reach the daemon](docs/learning/bug-key-never-reached-daemon.md) — an in-memory copy with no notice; `applySecrets()` in `reloadSettings` and a notice when the key is saved.
- [The Bluetooth headset microphone vanished from the list](docs/learning/bug-bluetooth-qt-pipewire-backend.md) — Qt's PipeWire backend hides the loopback; `QT_AUDIO_BACKEND=pulseaudio` is forced.
- ["GETRAN" came out as G-Tran/GTRAN](docs/learning/bug-vocabulary-never-reached-groq.md) — the Vocabulary did not go to Groq; it goes as `prompt` with a final period, and the `TextReplacer` guarantees it.
- [A standalone model without "progress" made the QML warn](docs/learning/bug-standalone-model-missing-progress.md) — a hidden bar still evaluates its binding; the standalone model goes out with the catalog fields.
- [The scrollbar that appears and disappears froze the window](docs/learning/bug-scrollbar-froze-window.md) — KDE's ScrollView took its width from the text; an endless layout loop. The bar is an overlay.
- [The glow that follows the mouse showed up clipped to a square](docs/learning/bug-glow-clipped-to-square.md) — a `clip` or a shape that ends before the gradient reaches zero leaves a straight edge; draw with the exact shape. The header's glow lives in the window, outside the page's clip.
- [The window did not follow Plasma's theme change](docs/learning/bug-window-ignored-live-theme-change.md) — the app name changed after the `QApplication`; Kirigami read colors that nobody reread. Final name before it.
- [A value computed in the getter never reaches the disk through the draft](docs/learning/bug-getter-computed-value-never-saved.md) — `cloudProvider` came from `provider`; passing through Local and applying saved nothing, and the Cloud went back to Groq. Write in the source's setter.
- [No surr notification appeared, from 0.1 to 0.8](docs/learning/bug-notifications-never-appeared.md) — with no component, KNotification looks for `Surr.notifyrc` (the app name); the file is `surr.notifyrc`. Every notification is born in `newNotification()`.
- ["Save key" never appeared in Post-processing](docs/learning/bug-save-key-button-never-appeared.md) — a row shown from its children's `visible` never comes back: in QML it reads false inside a hidden parent.

## Environment, dependency and library gotchas

- [A portal restart turns into `org.kde.konsole`](docs/learning/gotcha-restarted-portal-becomes-konsole.md) — surr launched from the terminal loses its app-id when the portal restarts; test through the autostart unit.
- [Exiting the process drops the async D-Bus message](docs/learning/gotcha-async-dbus-dies-on-exit.md) — wait for the `QDBusPendingCallWatcher`; `Qt.quit()` does not close `QQuickView`.
- [A `ScrollView` child uses `availableWidth`](docs/learning/gotcha-scrollview-availablewidth.md) — with the window's width, the scrollbar covers the right margin.
- [The `settings` test does not run without a display](docs/learning/gotcha-settings-test-needs-display.md) — linking `Qt6::Gui` changes `QTEST_MAIN`; without a session, `QT_QPA_PLATFORM=offscreen`.
- [`appstreamtest` validates the INSTALLED metainfo](docs/learning/gotcha-appstreamtest-validates-installed.md) — without installing, it passes without validating; validate the source with `appstreamcli`.
- [The C++ digit separator breaks scanners](docs/learning/gotcha-digit-separator-breaks-scanner.md) — `90'000` fools a naive scanner; test every check in both directions.
- [`PIPESTATUS` is bash's; in zsh the verdict vanishes](docs/learning/gotcha-pipestatus-in-zsh.md) — never pipe `verify.sh`; redirect to a file of your own (`mktemp`) and read `$?`.
- [Moving the project folder ruins `build/`](docs/learning/gotcha-moving-folder-breaks-build.md) — the `CMakeCache` stores absolute paths; delete and reconfigure.
- [README screenshots](docs/learning/gotcha-readme-screenshots.md) — `tools/design/readme.sh`: nested KWin, scale 2, both themes; capsule on a transparent background, window on a card with the stage.
- [FormCard paints over the footer](docs/learning/gotcha-formcard-paints-outside-clip.md) — the ShadowedRectangle ignores the clip; `layer.enabled` on the page cuts it.
- [A "model" role leaves everything undefined in the delegate](docs/learning/gotcha-qml-model-role-collides-with-delegate.md) — never use `model`, `index` or `modelData` as a role.
- [i18n in QML needs the KLocalizedContext](docs/learning/gotcha-klocalizedcontext-in-qml.md) — Kirigami Addons calls `i18ndc`; every QML engine needs `KLocalization::setupLocalizedContext`.
- [Qt's qmltestrunner cannot load the app's QML](docs/learning/gotcha-stock-qmltestrunner-without-ki18n.md) — `KI18n.i18n` needs the localized context; run labs and QML tests through `surr-qmltest`.
- [gettext ignores the chosen language in the C locale](docs/learning/gotcha-gettext-ignores-language-in-c-locale.md) — with LC_MESSAGES=C/C.UTF-8, KI18n returns English; `apply()` switches LC_MESSAGES to an installed UTF-8 locale.
- [A KConfig is never empty on a Plasma desktop](docs/learning/gotcha-kconfig-merges-kdeglobals.md) — it merges `kdeglobals` from `XDG_CONFIG_DIRS`; to know whether `surrrc` exists, check the file.
- [Opening the history creates the database](docs/learning/gotcha-sqlite-creates-file-on-open.md) — a read tool checks the file first; tests use a temporary XDG.
- [QAudioDecoder reports an error and then "finished"](docs/learning/gotcha-qaudiodecoder-error-then-finished.md) — plan B (ffmpeg) fired twice.
- [A .qrc resource in a static library](docs/learning/gotcha-qrc-resources-in-static-library.md) — without `Q_INIT_RESOURCE`, the linker discards it.
- [The LLM connection timeout and the thinking model](docs/learning/gotcha-llm-connection-timeout-and-thinking-model.md) — the timeout stops at the send; at least 4096 output tokens.
- [AppStream: translate the item, not the list](docs/learning/gotcha-appstream-translate-item-not-list.md) — `<li xml:lang>`, never `<ul xml:lang>`.
- [surr-snapshot renders in software](docs/learning/gotcha-snapshot-without-gpu.md) — MultiEffect and shaders disappear without a warning; check GPU effects on Xvfb with llvmpipe.
- [A Behavior on a readonly property takes the component down](docs/learning/gotcha-behavior-on-readonly-property.md) — an error only at load ("Type … unavailable" on the page); qmllint does not flag it.
- [KWin blur behind the window](docs/learning/gotcha-kwin-blur-behind-window.md) — alpha before the window exists; the nested KWin takes the picture (variable in its environment) and only stays at scale 2 through `kscreen-doctor`.
- [The package test runs without the KDE theme and with another font](docs/learning/gotcha-package-test-without-kde-theme.md) — default keys and text measurements change; reproduce with Docker like the CI.
- [The Docker container only reaches the internet through the proxy](docs/learning/gotcha-docker-only-reaches-internet-via-proxy.md) — "Unable to connect to archive.ubuntu.com" means the proxy is missing, and it listens on the host: `--network host` and the proxy in APT.
- [/tmp is memory, and the whole build in parallel exhausts it](docs/learning/gotcha-tmp-in-memory-and-parallel-build.md) — a 7.7 GB tmpfs and 24 tasks: the judge died out of memory. `TMPDIR` on disk and 12 tasks.
- [dh_installsystemd --no-start does not reload systemd](docs/learning/gotcha-dh-installsystemd-no-start-no-reload.md) — the replaced unit stays stale until boot ("changed on disk"); `debian/surr.postinst` reloads.
- [The Ubuntu mirror is sometimes slow in CI](docs/learning/gotcha-slow-mirror-in-ci.md) — 338 MB in 55 min canceled a rehearsal at 60; the job has 120. Check the "Fetched" line before touching the code.
- [Resizing a live window and destroying it right after loses the size](docs/learning/gotcha-resize-before-destroy.md) — the resize waits for the platform to confirm; destroy first, resize after.
- [Pitfalls when designing a capsule style](docs/learning/gotcha-pitfalls-designing-capsule-style.md) — integer measures in software, the ShadowedRectangle border, FINAL `left`, waves without an outline.
- [The capsule only appears after KWin answers](docs/learning/gotcha-capsule-waits-for-kwin.md) — without a session bus it never appears; the snapshot uses `grabWindow`.
- [The null `disconnect` at the end of `--preview` is Qt exiting](docs/learning/gotcha-qt-warning-at-preview-exit.md) — `~QQuickWindow` after the app tears itself down; in the daemon, since 0.9, the controller exits before the app (`clean-output` test). Origin of a Qt warning: `%{backtrace}`.
- [Ollama in post-processing](docs/learning/gotcha-ollama-in-postprocessing.md) — a new model needs a new Ollama; a 4096 context cuts a ~5 min dictation; qwen3.5 rereads 500 tokens on the CPU; `ollama ps` underestimates RAM; 0.11.5 to 0.12.3 refuse "none"; `ollama pull hf.co/` without `template`/`params`/`system` comes without the recipe; a test `ollama rm` unloads the model in use.
- [Linking to a heading with an emoji on GitHub](docs/learning/gotcha-link-to-emoji-heading.md) — ⚙️ and 🎛️ leave an invisible U+FE0F in the id; `#-how-it-works` had no target. Check in the HTML from `gh api`.
- [Migrating from `~/.local` to the .deb from the terminal](docs/learning/gotcha-migrating-from-local-to-package.md) — stop the unit, apt, rename two files and recopy the autostart; nothing asks for permission. After that, update only through the .deb.
- [Updating through the .deb](docs/learning/gotcha-updating-via-deb.md) — a new .deb on top updates (0.8.0 → 0.8.1 proved); the same version does not reinstall; the open process stays on the old binary until restart.
- [QVERIFY inside a helper function only leaves that function](docs/learning/gotcha-qverify-in-helper-function.md) — the case goes on; a loop spun and the log filled /tmp (7.4 GB). `SURR_STEP` and `ulimit -f` in the red proofs.
- [QLatin1String with an accent never matches](docs/learning/gotcha-qlatin1string-with-accent.md) — it reads the UTF-8 bytes as Latin-1: "histórico" becomes "histÃ³rico". Accents go in `QStringLiteral`.
- [The setTransferTimeout deadline arrives as TimeoutError](docs/learning/gotcha-qnetworkreply-timeout.md) — in Qt 6.10, not `OperationCanceledError`; handling only the cancellation says "no network".
- [KWin's shadow shows through the translucent bar](docs/learning/gotcha-kwin-shadow-through-translucent-bar.md) — zero inside the window's shape; the side comes from a line outside the arc of the shifted layer.
- [T.AbstractButton takes no size from its content](docs/learning/gotcha-abstractbutton-no-implicit-size.md) — without `implicitWidth`/`implicitHeight` it is born 0 × 0, with no warning; the Capsule chips vanished from 0.4 to 0.6.
- [A bold state widens the label](docs/learning/gotcha-bold-state-widens-label.md) — the checked pill grew 3–4 px and pushed its neighbors; `ToggleLabel` reserves the bold width.
- [Breeze's `media-record-symbolic` is colored](docs/learning/gotcha-media-record-icon-colored.md) — only the shader tints it, and in software it came out red; `PageGlyph` draws the disc.
- [Measuring text contrast in an image](docs/learning/gotcha-measuring-contrast-in-image.md) — smoothed edges, subpixel fringes, glow copies and blinking fool it; `tst_contrast.qml` works around all four.
- [The T.Dialog footer hugs the edge](docs/learning/gotcha-dialog-footer-and-popup-grab.md) — the `footer` sits outside the `padding`; a popup grab waits for `opened`, not for a fixed time.
- [The app icon in Plasma](docs/learning/gotcha-app-icon-in-plasma.md) — `currentColor` without `current-color-scheme` comes out black; the window sends its icon to KWin; the test isolates `XDG_DATA_HOME`.
- [In zsh, `$var` does not split into several words](docs/learning/gotcha-zsh-no-word-splitting.md) — `set -- $spec` and `$CMD args` pass a single string; use `${=var}` or an array.
- [In the lab, a composite control's state is simulated on the child](docs/learning/gotcha-lab-composite-control-state.md) — hover in the middle of the segmented control hits the checked option; focus on the root does not light a ring.
- [Software grabImage at scale 2 keeps only a quarter](docs/learning/gotcha-grabimage-software-scale-2.md) — it crops the window doubled by the logical measures, with no warning; a lab photo goes through `tools/design/capture.js`.
- [The version can leave main while the branch is in review](docs/learning/gotcha-version-published-during-review.md) — check `gh release list` before the PR and the merge; the branch's one becomes the next minor, and the published one stays intact in conflicts.
- [The LLM that generates training data copies the examples in the rules](docs/learning/gotcha-data-generator-copies-prompt.md) — the examples' phone number and date repeated, "09h15", "17h00"; redraw what was copied and refuse what the label does not decide.
- [Training Gemma 4 E2B on a 12 GB RTX 3060](docs/learning/gotcha-training-gemma4-e2b-on-3060.md) — PLE on the CPU, several utterances per sequence with the prompt once, shared K/V only in the answer; 8 GiB peak.
- [A LoRA merged into a QAT model loses the tuning in Q4_0](docs/learning/gotcha-lora-merged-into-qat-model.md) — rounding returns the weights to the grid; `merge_q4_0.py` writes the tuning into the official Q4_0 with stochastic rounding; Ollama 0.40 refuses ADAPTER.
- [Training data needs the size and balance of real use](docs/learning/gotcha-training-data-balance.md) — an utterance of 36 words against 9 in the cases, signal plus subject versus command; validation does not flag it. Run `balance.py`.
- [moc loses the class with an odd quote in a raw string](docs/learning/gotcha-moc-loses-class-with-odd-quote.md) — an empty `.moc` with no error, "undefined reference to vtable" in the linker; bodies outside the class.
- [Model pages on Hugging Face](docs/learning/gotcha-hugging-face-pages.md) — a badge without a link stacks; a SHA-256 in a table overflows; `> [!NOTE]` becomes a callout; `no` becomes `false` in PyYAML; the pt-BR page renders at `blob/main/README.pt-BR.md`, in a wider column; capture the published page.
- [The license is checked on the original model](docs/learning/gotcha-check-license-on-original-model.md) — Whisper Turbo is MIT; the conversion said apache-2.0 and surr copied it until 0.5.
- [Qt's editable combo replaces the text with the list item](docs/learning/gotcha-editable-combo-replaces-text.md) — on load and on every list change `editText` becomes the current item; Transcription and Post-processing (0.8.1) use a separate field + list.
- [In zsh, `path` is PATH](docs/learning/gotcha-zsh-path-variable.md) — `for path in …` wipes PATH and every command becomes "command not found"; use another name.

## Architecture decisions

- [One path tears down the portal session](docs/learning/decision-single-owner-for-session-teardown.md) — tearing down has one owner; reopening goes through the `active || opening` guard.
- [The capsule state crosses into QML as an integer](docs/learning/decision-capsule-state-as-int.md) — a new value only at the end of the enum; the `qml-enum` check verifies it.
- [The "done" verdict is the `rc` of `verify.sh`](docs/learning/decision-verdict-is-verify-exit-code.md) — only a check the machine decides and that is known to turn red gets in.
- [Project freeze](docs/learning/decision-project-frozen.md) — no spontaneous audit; change only on Daniel's explicit request or a real defect.
- [Local engine: transcribe.cpp in a separate process, with Vulkan](docs/learning/decision-local-engine.md) — a driver crash kills only the child; exiting returns the VRAM; auto = discrete GPU.
- [Kubuntu package](docs/learning/decision-kubuntu-package.md) — portable CPU, runtime modules and the init that reaps the orphaned engine in the container test.
- [The self-hosted Whisper server has no default address](docs/learning/decision-no-default-self-hosted-server-url.md) — public repository; empty default until the user types it.
- [The start sound mutes the beginning of the recording](docs/learning/decision-start-sound-mutes-recording-start.md) — a 380 ms guard, measured with the virtual microphone.
- [Services assembled in one place](docs/learning/decision-services-assembled-in-one-place.md) — daemon, window and CLI through the same code; key read on the spot.
- [A multi-line box grows with the text](docs/learning/decision-text-boxes-grow.md) — a fixed height hid the end of the list; `GrowingTextArea` grows and the page follows the cursor.
- [The default prompt is "Natural dictation"](docs/learning/decision-natural-dictation-prompt.md) — self-correction, lists, spoken commands; Vocabulary, words and Replacements go to the LLM; 53/53 on Haiku 5.5.
- [The settings window has its own look](docs/learning/decision-window-custom-visuals.md) — palette in Brand.js and controls on QtQuick.Templates; no FormCard; the wheel scrolls the page.
- [The settings window has no system frame](docs/learning/decision-frameless-window.md) — QML drags and resizes through the compositor; shadow from KWindowShadow; corners by mask only with a GPU.
- [The capsule has styles, and the daemon and the window draw the same one](docs/learning/decision-capsule-styles.md) — CapsuleView translates, the style only draws; window with a 24 px margin and the margin discounted.
- [Local LLM without reasoning, at temperature 0, with a suggested model](docs/learning/decision-local-postprocess-model.md) — Ollama and llama.cpp profiles; the page suggests surr-ditado:e2b, gemma4:12b (GPU) and nemotron-3.5-bolt (CPU), without making them the default.
- [The capsule follows Plasma's theme](docs/learning/decision-capsule-follows-theme.md) — `Capsule/theme` (auto, light, dark) reread on every recording; light and dark versions drawn; the window's state tones, except Done on the teal capsule and the shape amber of the warning in light.
- [The capsule draws at each size](docs/learning/decision-capsule-draws-per-size.md) — `unit` and `px()`, never `scale`: at Large, bars 3, 4, 4, 4 and steps 7, 7, 7, 8 → 4 and 8.
- [The app icon is the brand, on each size's grid](docs/learning/decision-app-icon-is-the-brand.md) — a violet square with the white microphone, one SVG per size through `icon.py`; the `icon` check compares.
- [Fine-tuning uses no Claude text](docs/learning/decision-finetune-without-claude-data.md) — the Usage Policy forbids distilling Claude; data from gemma4:12b and from a program that undoes the writing; the key only measures Haiku.
- [The fine-tuned model is chosen by a rule written beforehand](docs/learning/decision-finetuned-model-selection.md) — 1 or 2 cases swing back and forth between points; a rule in the diary before measuring, a blind test once, only on the chosen one.
- [Transcription has Local and Cloud, and the Cloud is a catalog](docs/learning/decision-cloud-catalog.md) — a provider is an entry in `transcription.json`, two formats in code; a borrowed key only at the official address.
- [Updating through surr itself is a transaction with a root helper](docs/learning/decision-self-update-transaction.md) — signed manifest, a helper through pkexec that checks again, a supervisor that only confirms with the new one up, automatic rollback and a journal with boot recovery.
- [The models come from copies in the project's Hugging Face account](docs/learning/decision-model-copies-on-hugging-face.md) — same file and same SHA-256, origin in `origin`; a full page on each, in English with a pt-BR version; the surr model is installed by a button.
- [The interface speaks three languages through KI18n](docs/learning/decision-interface-languages.md) — English source, pt_BR and es catalogs next to the binary, KLocalizedQmlContext switches live, JSON texts translated at use time.

## Approaches that did NOT work

- [Whisper's `prompt` alone does not pin an acronym's spelling](docs/learning/failed-whisper-prompt-does-not-pin-acronym.md) — it imitates style, does not obey a list; the guarantee goes after the transcription.
- [Turning off qwen3's reasoning through Ollama](docs/learning/failed-disable-qwen3-reasoning-in-ollama.md) — the 2025 qwen3 always thinks through `/v1`; `reasoning_effort` none puts it in the text, closed by `</think>`, which surr removes.
- [N-gram speculation on long dictation, on the CPU](docs/learning/failed-ngram-speculation-on-cpu.md) — 72 s became 112 and 155 s; the answer's punctuation breaks the sequences that repeat the speech.

## Performance notes

- [How long Local mode takes](docs/learning/performance-local-transcription-and-files.md) — a 10 s clip and a 5 min file, per model, on the GPU and the CPU.
- [Which local LLM to use in post-processing](docs/learning/performance-local-llm-postprocessing.md) — 21 models: gemma4:12b 52/53 in 0.9 s on the GPU; nemotron-3.5-bolt 49/53 in 2.4 s on the CPU; Haiku 5.5 (cloud) 53/53 in 0.6 s; tuned E2B 52/53 in 1 s on the CPU. Data in `tools/llm-bench/`.

## External references

- [Cloud transcription providers](docs/learning/reference-transcription-providers.md) — who transcribes through an API, the path and the fields of each (gpt-transcribe, xAI, Deepgram, ElevenLabs…), models and shutdowns; sources from 2026-12-03.

## How Daniel wants the work

- [How Daniel wants the work done on surr](docs/learning/feedback-how-daniel-wants-the-work.md) — add without removing, state the obvious, stop only with everything delivered and published.
