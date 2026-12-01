#pragma once

#include <QString>

namespace surr::EnginePaths {

/**
 * Onde está o `surr-engine`. Ordem: `$SURR_ENGINE`; ao lado do executável em
 * uso (é o caso do build de desenvolvimento, `build/bin`); o caminho instalado
 * (libexec). Devolve vazio se nenhum existir.
 */
QString engine();

/**
 * O modelo do VAD. Ordem: `$SURR_VAD_MODEL`; o instalado
 * (`share/surr/models`); o da árvore de fontes (desenvolvimento).
 */
QString vadModel();

/// Um clipe de fala curto embutido, para o botão "Testar" do modo Local.
QString sampleClip();

} // namespace surr::EnginePaths
