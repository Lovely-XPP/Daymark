import QtQuick

Text {
    property int px: 14
    property bool strong: false
    font.family: Desk.fontFamily
    font.pixelSize: px
    font.weight: strong ? Font.DemiBold : Font.Normal
    color: Desk.ink
    verticalAlignment: Text.AlignVCenter
    textFormat: Text.PlainText
    elide: Text.ElideRight
}
