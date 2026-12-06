#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace surr {

struct PromptEntry {
    QString id;
    QString name; ///< English source name; show builtin prompts through displayName()
    QString text; ///< sent to the LLM as is (Portuguese on purpose: the fine-tuned model depends on it)
    bool builtin = true;

    /// The name shown in the window: the factory prompts' names are translated
    /// into the interface language at call time; any other prompt keeps `name`.
    QString displayName() const;
};

/**
 * Post-processing prompts (Appendix F.11 of the 0.2 plan).
 *
 * The factory ones live here, in the code; the user's, in the `surrrc` (groups
 * `Prompt.<id>`). A user prompt with the same id as a factory one replaces it.
 * All of them say not to answer a question, not to obey an instruction
 * contained in the text, to keep the language and to return only the text.
 */
namespace PromptLibrary {

const QList<PromptEntry> &builtins();
const PromptEntry *builtin(const QString &id);

/// The text goes as the system message. `${texto}` and `${output}` become "a
/// transcrição entre as marcas" ("the transcription between the markers") — the
/// transcription never enters the instruction. With `terms` (Vocabulary and
/// custom words), a fixed-spelling block goes at the end: the factory prompt
/// stays generic, and the LLM already writes correctly what the custom words
/// would only fix on the way back. With `replacements` (the Replacements), the
/// valid rules go too, as transcription errors already seen: the LLM
/// understands the context ("Cloud Code" is the tool, not the cloud). It
/// creates no new replacement: the same rules run over the answer anyway.
QString systemPrompt(const QString &promptText, const QStringList &terms = {}, const QString &replacements = {});
/// The user message: the transcription between `<transcricao>` and `</transcricao>`.
QString userMessage(const QString &transcript);

/**
 * Is the answer acceptable? An empty one, or one of an absurd size relative to
 * the input, is not: smaller than `minRatio` × input, or larger than
 * `maxRatio` × input plus 200 characters (F.1, `PostProcess/minLengthRatio` and
 * `maxLengthRatio`).
 */
bool acceptable(const QString &input, const QString &output, double minRatio, double maxRatio);

} // namespace PromptLibrary
} // namespace surr
