// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Componente novo do PMedia (não existe no Fine, PImage, Vox nem PText). Candidato à Perspicio UI:
// precisa de aprovação visual antes de entrar na biblioteca (veja docs/PERSPICIO-UI.md).
import QtQuick
import QtQuick.Shapes
import Perspicio.UI

// Ícones de mídia vetoriais, desenhados com traço arredondado na cor do tema. Não dependem do
// tema de ícones instalado nem de fontes com símbolos especiais, e ficam nítidos em qualquer
// tamanho (desenho em uma grade de 24 × 24).
Item {
    id: icon

    property string name: "play"
    property color color: Theme.text
    property real strokeWidth: 1.8

    implicitWidth: 22
    implicitHeight: 22

    // Cada ícone: lista de traços. f = preenchido; sem f = só contorno.
    readonly property var paths: ({
        "play":        [{ d: "M8 5.2v13.6l11-6.8z", f: true }],
        "pause":       [{ d: "M6.8 5h3.6v14H6.8z M13.6 5h3.6v14h-3.6z", f: true }],
        "stop":        [{ d: "M6.5 6.5h11v11h-11z", f: true }],
        "previous":    [{ d: "M6 5.5v13" }, { d: "M19 5.8v12.4L8.6 12z", f: true }],
        "next":        [{ d: "M18 5.5v13" }, { d: "M5 5.8v12.4L15.4 12z", f: true }],
        "rewind":      [{ d: "M11.5 6.5v11L4 12z M20 6.5v11L12.5 12z", f: true }],
        "forward":     [{ d: "M12.5 6.5v11L20 12z M4 6.5v11L11.5 12z", f: true }],
        "shuffle":     [{ d: "M3 7h3.5c4.5 0 6.5 10 11 10H21 M3 17h3.5c1.6 0 2.8-1.4 3.8-3.2 M13.7 10.2C14.7 8.4 15.9 7 17.5 7H21 M18 4l3 3-3 3 M18 14l3 3-3 3" }],
        "repeat":      [{ d: "M4 11.5V9.5a3 3 0 0 1 3-3h12.5 M16.5 3.5l3 3-3 3 M20 12.5v2a3 3 0 0 1-3 3H4.5 M7.5 20.5l-3-3 3-3" }],
        "repeat-one":  [{ d: "M4 11.5V9.5a3 3 0 0 1 3-3h12.5 M16.5 3.5l3 3-3 3 M20 12.5v2a3 3 0 0 1-3 3H4.5 M7.5 20.5l-3-3 3-3 M11 10.8l1.6-1v4.8" }],
        "volume":      [{ d: "M3.8 9.4h3.4L11.8 5.6v12.8l-4.6-3.8H3.8z", f: true }, { d: "M15.2 9a4.2 4.2 0 0 1 0 6 M17.8 6.4a7.8 7.8 0 0 1 0 11.2" }],
        "volume-low":  [{ d: "M3.8 9.4h3.4L11.8 5.6v12.8l-4.6-3.8H3.8z", f: true }, { d: "M15.2 9a4.2 4.2 0 0 1 0 6" }],
        "mute":        [{ d: "M3.8 9.4h3.4L11.8 5.6v12.8l-4.6-3.8H3.8z", f: true }, { d: "M15.5 9.5l5 5 M20.5 9.5l-5 5" }],
        "queue":       [{ d: "M4 6h16 M4 11h16 M4 16h9" }, { d: "M16 14v6l5-3z", f: true }],
        "fullscreen":  [{ d: "M4 9V4h5 M15 4h5v5 M20 15v5h-5 M9 20H4v-5" }],
        "unfullscreen":[{ d: "M9 4v5H4 M15 4v5h5 M20 15h-5v5 M4 15h5v5" }],
        "subtitles":   [{ d: "M3 5.5h18v13H3z M6.5 12.5h5 M14 12.5h3.5 M6.5 15.5h3 M12 15.5h5.5" }],
        "audiotrack":  [{ d: "M5 10v4 M9 7v10 M13 4v16 M17 8v8 M21 11v2" }],
        "speed":       [{ d: "M4.6 17.5a8.5 8.5 0 1 1 14.8 0 M12 13.5l4.2-4.6" }],
        "library":     [{ d: "M4.5 4h3v16h-3z M10 4h3v16h-3z M15.3 4.6l2.9-.8 4 15.5-2.9.8z" }],
        "mini":        [{ d: "M3 5h18v14H3z" }, { d: "M12 11.5h6.5v5H12z", f: true }],
        "equalizer":   [{ d: "M6 4v5 M6 13v7 M12 4v9 M12 17v3 M18 4v2 M18 10v10 M4 11h4 M10 15h4 M16 8h4" }],
        "more":        [{ d: "M5 10.2a1.8 1.8 0 1 0 0 3.6a1.8 1.8 0 1 0 0-3.6z M12 10.2a1.8 1.8 0 1 0 0 3.6a1.8 1.8 0 1 0 0-3.6z M19 10.2a1.8 1.8 0 1 0 0 3.6a1.8 1.8 0 1 0 0-3.6z", f: true }],
        "back":        [{ d: "M15 5l-7 7 7 7" }],
        "heart":       [{ d: "M12 19.5s-7.5-4.6-7.5-10a4.2 4.2 0 0 1 7.5-2.6 4.2 4.2 0 0 1 7.5 2.6c0 5.4-7.5 10-7.5 10z" }],
        "heart-full":  [{ d: "M12 19.5s-7.5-4.6-7.5-10a4.2 4.2 0 0 1 7.5-2.6 4.2 4.2 0 0 1 7.5 2.6c0 5.4-7.5 10-7.5 10z", f: true }],
        "close":       [{ d: "M6 6l12 12 M18 6L6 18" }],
        "folder":      [{ d: "M3.5 7a1.5 1.5 0 0 1 1.5-1.5h4.5l2 2H19a1.5 1.5 0 0 1 1.5 1.5v8A1.5 1.5 0 0 1 19 18.5H5A1.5 1.5 0 0 1 3.5 17z" }],
        "file":        [{ d: "M6.5 3.5h7.5l4 4v13h-11.5z M14 3.5v4h4" }],
        "note":        [{ d: "M9.5 17.5V6l10-2.2v11.5" }, { d: "M5 17.5a2.5 2.2 0 1 0 5 0a2.5 2.2 0 1 0-5 0z M15 15.3a2.5 2.2 0 1 0 5 0a2.5 2.2 0 1 0-5 0z", f: true }],
        "film":        [{ d: "M3.5 5.5h17v13h-17z M7.5 5.5v13 M16.5 5.5v13 M3.5 9.5h4 M3.5 14.5h4 M16.5 9.5h4 M16.5 14.5h4" }],
        "recent":      [{ d: "M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z M12 7.5V12l3 2" }],
        "playlist":    [{ d: "M4 6h12 M4 11h12 M4 16h7 M16.5 18V10.5l4-1" }, { d: "M14 18a2 1.8 0 1 0 4 0a2 1.8 0 1 0-4 0z", f: true }],
        "trash":       [{ d: "M5 7h14 M9.5 7V4.5h5V7 M7 7l1 13h8l1-13" }],
        "camera":      [{ d: "M4 7.5h3l2-2.5h6l2 2.5h3v11H4z M12 9.8a3.2 3.2 0 1 0 0 6.4a3.2 3.2 0 1 0 0-6.4z" }],
        "adjust":      [{ d: "M4 7h9 M17 7h3 M4 17h3 M11 17h9 M15 4.5v5 M9 14.5v5" }],
        "chapters":    [{ d: "M5 5.5h14 M5 10h14 M5 14.5h9 M5 19h6" }],
        "plus":        [{ d: "M12 5v14 M5 12h14" }],
        "search":      [{ d: "M10.5 4a6.5 6.5 0 1 0 0 13a6.5 6.5 0 1 0 0-13z M15.5 15.5L20 20" }],
        "info":        [{ d: "M12 3.5a8.5 8.5 0 1 0 0 17a8.5 8.5 0 1 0 0-17z M12 11v5.5 M12 7.8v.4" }],
        "check":       [{ d: "M5 12.5l4.5 4.5L19 7.5" }],
        "drag":        [{ d: "M8 7h8 M8 12h8 M8 17h8" }],
        "expand":      [{ d: "M14 4h6v6 M20 4l-7 7 M10 20H4v-6 M4 20l7-7" }]
    })

    readonly property var parts: paths[name] !== undefined ? paths[name] : []

    component Part: ShapePath {
        id: part
        property var spec: null
        readonly property bool filled: spec !== null && spec.f === true
        strokeColor: spec === null || filled ? "transparent" : icon.color
        strokeWidth: spec === null || filled ? -1 : icon.strokeWidth
        fillColor: spec !== null && filled ? icon.color : "transparent"
        capStyle: ShapePath.RoundCap
        joinStyle: ShapePath.RoundJoin
        PathSvg { path: part.spec ? part.spec.d : "" }
    }

    Shape {
        width: 24
        height: 24
        anchors.centerIn: parent
        scale: Math.min(icon.width, icon.height) / 24
        preferredRendererType: Shape.CurveRenderer

        Part { spec: icon.parts.length > 0 ? icon.parts[0] : null }
        Part { spec: icon.parts.length > 1 ? icon.parts[1] : null }
    }
}
