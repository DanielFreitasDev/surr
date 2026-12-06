---
name: moc loses the class when a raw string inside it has an odd quote
description: R"(… " …)" in the body of a class with Q_OBJECT makes moc 6.10 generate an empty .moc, without error; the symptom is "undefined reference to vtable" in the linker.
type: project
category: gotcha
date: 2026-12-02
---
A raw string (`R"(…)"`) with an odd number of quotes, written inside the body of
a class with `Q_OBJECT`, makes moc lose the whole class. It gives no error: only
a note, and the `.moc` comes out empty.

**Problem/Context:** the `llmmodelinstaller` test (plan 0.6) had the case bodies
inside the class, with the fake Ollama's JSON answers in raw strings. The link
failed with `undefined reference to vtable for LlmModelInstallerTest`, and
`build-dev/tests/llmmodelinstaller_autogen/include/LlmModelInstallerTest.moc`
had 0 bytes. The moc is 6.10.2 from Kubuntu 26.04.

**Why it matters:** the symptom points to the wrong place. The linker error
talks about a vtable, `cmake --build` goes past moc's note without highlighting
it, and the string looks innocent.

**How to apply:** in a class with `Q_OBJECT` (tests included), declare the
methods in the class and define the bodies outside it, or use ordinary strings
with escapes. Outside the class body, the same raw string does no harm. A linker
complaining about a vtable in a Qt class: open the generated `.moc` before
touching CMake.

**Evidence:** reproduced with `/usr/lib/qt6/libexec/moc` 6.10.2 on minimal files
(2026-12-02). A loose quote (`R"(a loose " quote)"`) inside the class gave 0
bytes and `note: No relevant classes found. No output generated.`. Two paired
quotes, an unpaired brace, several lines or the same string in a function
defined outside the class generated the `.moc` normally. Fix:
`tests/LlmModelInstallerTest.cpp`, with the cases defined outside the class.
