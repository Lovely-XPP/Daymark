import QtQuick

Item {
    id: glyph
    property string name
    property color color: Desk.secondary
    property int size: 18
    implicitWidth: size
    implicitHeight: size
    Image {
        anchors.fill: parent
        sourceSize: Qt.size(glyph.size * 3, glyph.size * 3)
        source: glyph.name ? "image://glyph/" + glyph.name + "/" + glyph.color.toString().slice(-6) : ""
        smooth: true
        mipmap: true
    }
}
