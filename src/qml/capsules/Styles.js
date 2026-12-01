.pragma library

/*
 * O catálogo da cápsula, num lugar só: a cápsula de verdade (CapsuleView.qml,
 * dentro da janela do daemon) e a página Cápsula das Configurações leem daqui.
 *
 * Estilo desconhecido (um surrrc editado à mão, um estilo que um dia saia) cai
 * na Clássica, que é a cápsula de sempre — nunca numa cápsula vazia.
 * `accent` é a cor do estilo quando o usuário não escolhe outra.
 */
var styles = [
    { id: "classica", name: "Clássica", file: "CapsuleClassic.qml", accent: "#e05252",
      description: "A de sempre: pílula escura, ponto que pulsa e barras de nível." },
    { id: "aurora", name: "Aurora", file: "CapsuleAurora.qml", accent: "#b57cff",
      description: "A cara do surr: borda em gradiente que gira, brilho e ondas coloridas." },
    { id: "ilha", name: "Ilha", file: "CapsuleIsland.qml", accent: "#ff453a",
      description: "Preta e compacta: estica e encolhe conforme o que tem a dizer." },
    { id: "onda", name: "Onda", file: "CapsuleWave.qml", accent: "#7c9cff",
      description: "Ondas sobrepostas que respiram com a sua voz." },
    { id: "orbe", name: "Orbe", file: "CapsuleOrb.qml", accent: "#8b5cf6",
      description: "Uma esfera de luz que pulsa enquanto você fala." },
    { id: "minima", name: "Mínima", file: "CapsuleMinimal.qml", accent: "#e05252",
      description: "Só o essencial: um ponto e o tempo, quase invisível." },
    { id: "neon", name: "Neon", file: "CapsuleNeon.qml", accent: "#00e5ff",
      description: "Tubo de neon e barras espelhadas que brilham no escuro." },
    { id: "vidro", name: "Vidro claro", file: "CapsuleGlass.qml", accent: "#6246ea",
      description: "Clara e fosca, feita para papéis de parede claros." },
    { id: "terminal", name: "Terminal", file: "CapsuleTerminal.qml", accent: "#33ff66",
      description: "Fósforo verde, letra de máquina e cursor piscando." },
    { id: "espectro", name: "Espectro", file: "CapsuleSpectrum.qml", accent: "#ff6b7a",
      description: "Analisador de espectro largo, em arco-íris espelhado." }
]

/// O estilo pelo id; desconhecido vira a Clássica.
function find(id) {
    for (var i = 0; i < styles.length; ++i) {
        if (styles[i].id === id) {
            return styles[i]
        }
    }
    return styles[0]
}

/*
 * A janela da cápsula tem tamanho fixo (por tamanho escolhido): todo estilo
 * cabe nela, com folga para sombra e brilho. Ela é transparente e não recebe
 * clique, então a folga não atrapalha nada.
 *
 * `pad` é a distância entre a cápsula e a borda da janela do lado da borda da
 * tela: é o espaço que brilho e sombra têm para se apagar sem bater na borda
 * da janela, onde virariam um corte reto. O C++ aproxima a janela da borda da
 * tela na mesma medida, e a cápsula fica exatamente onde sempre ficou.
 * Estilo cabe em (width − 2·pad) × (height − 2·pad).
 */
var canvas = { width: 560, height: 144, pad: 24 }

var sizes = [
    { id: "small", name: "Pequena", scale: 0.85 },
    { id: "medium", name: "Média", scale: 1.0 },
    { id: "large", name: "Grande", scale: 1.2 }
]

function sizeScale(id) {
    for (var i = 0; i < sizes.length; ++i) {
        if (sizes[i].id === id) {
            return sizes[i].scale
        }
    }
    return 1.0
}

var placements = [
    { id: "bottom", name: "Embaixo" },
    { id: "top", name: "Em cima" }
]

/// Cores prontas (a primeira é a vermelha de sempre).
var swatches = [
    { name: "Vermelho", color: "#e05252" },
    { name: "Coral", color: "#ff6b7a" },
    { name: "Laranja", color: "#ff9f43" },
    { name: "Âmbar", color: "#ffc857" },
    { name: "Verde", color: "#4caf72" },
    { name: "Turquesa", color: "#1fd1c1" },
    { name: "Azul", color: "#4f8cff" },
    { name: "Violeta", color: "#7c5cff" },
    { name: "Rosa", color: "#ff5fa2" },
    { name: "Branco", color: "#f2f2f4" }
]

/// "#rrggbb" válido? (o surrrc pode ter sido editado à mão)
function isHex(text) {
    return /^#[0-9a-fA-F]{6}$/.test(String(text))
}

/*
 * A cor da cápsula: "" é a do estilo, "system" é a cor de destaque do Plasma
 * e "#rrggbb" é a escolhida. Qualquer outra coisa vira a do estilo.
 */
function accentFor(styleId, choice, systemAccent) {
    if (choice === "system") {
        return systemAccent
    }
    if (isHex(choice)) {
        return choice
    }
    return find(styleId).accent
}

/// Mistura duas cores "#rrggbb" (t de 0 a 1), para gradientes calculados.
function mix(a, b, t) {
    var ca = parse(a)
    var cb = parse(b)
    var k = Math.max(0, Math.min(1, t))
    var out = "#"
    for (var i = 0; i < 3; ++i) {
        var v = Math.round(ca[i] + (cb[i] - ca[i]) * k).toString(16)
        out += v.length < 2 ? "0" + v : v
    }
    return out
}

function parse(hex) {
    var h = String(hex)
    if (h.length === 9) {
        h = "#" + h.substring(3) // #aarrggbb → #rrggbb
    }
    return [parseInt(h.substring(1, 3), 16), parseInt(h.substring(3, 5), 16), parseInt(h.substring(5, 7), 16)]
}
