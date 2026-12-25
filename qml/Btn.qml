import QtQuick
import QtQuick.Controls

Button {
    id: b
    property string glyph: ""
    property string kind: "outline"
    property string tip: ""
    property int px: 14
    property int iconSize: 17
    readonly property bool solid: kind==="primary" || kind==="danger"
    property color tone: solid ? Desk.primaryText : kind==="link" ? Desk.teal : Desk.secondary
    implicitHeight: 38
    implicitWidth: text ? Math.ceil(inner.implicitWidth)+ (kind==="link"? 8 : 30) : height
    padding: 0
    hoverEnabled: true
    scale:down && Desk.motion ? .965 : 1
    Behavior on scale { enabled:Desk.motion; ScaleAnimator { duration:100; easing.type:Easing.OutCubic } }
    opacity: enabled ? 1 : .45
    Accessible.name: text || tip
    ToolTip.visible: hovered && !!tip
    ToolTip.delay: 520
    ToolTip.text: tip
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    background: Rectangle {
        radius: 9
        readonly property color fill: b.kind==="primary" ? Desk.primary : Desk.danger
        color: b.solid ? (b.down ? Qt.darker(fill,1.12) : b.hovered ? (Desk.dark ? Qt.lighter(fill,1.08) : Qt.darker(fill,1.07)) : fill)
            : b.down ? Desk.soft : b.hovered ? Desk.hover : b.kind==="outline" ? Desk.surface : "transparent"
        border.width: b.visualFocus || b.kind==="outline" ? 1 : 0
        border.color: b.visualFocus?Desk.teal:Desk.outline
        Behavior on color { enabled:Desk.motion; ColorAnimation { duration: 100 } }
    }
    contentItem: Item {
        Row {
            id: inner
            anchors.centerIn: parent
            spacing: 7
            Icon { visible: !!b.glyph; name: b.glyph; size: b.iconSize; color: b.tone; anchors.verticalCenter: parent.verticalCenter }
            Txt { visible: !!b.text; text: b.text; px: b.px; color: b.tone; strong: b.solid; anchors.verticalCenter: parent.verticalCenter }
        }
    }
}
