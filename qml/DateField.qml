pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

Button {
    id: field

    property string value: ""
    property bool allowEmpty: true
    property string latestDate: ""
    property string today: Qt.formatDate(new Date(), "yyyy-MM-dd")
    signal picked(string iso)

    implicitWidth: 190
    implicitHeight: 40
    padding: 0
    hoverEnabled: true
    text: value ? Desk.fmt(value, qsTr("yyyy年M月d日")) : qsTr("选择日期")
    onClicked: calendar.visible ? calendar.close() : calendar.open()
    Keys.onReturnPressed: calendar.open()
    Keys.onEnterPressed: calendar.open()
    Keys.onDownPressed: calendar.open()
    HoverHandler { cursorShape: Qt.PointingHandCursor }

    background: Rectangle {
        radius: 8
        color: Desk.surface
        border.color: calendar.visible || field.visualFocus ? Desk.teal
                    : field.hovered ? Desk.muted : Desk.outline
        Behavior on border.color { enabled: Desk.motion; ColorAnimation { duration: 120 } }
    }
    contentItem: Item {
        Icon {
            id: leading
            anchors { left: parent.left; leftMargin: 11; verticalCenter: parent.verticalCenter }
            name: "calendar"
            size: 16
            color: calendar.visible ? Desk.teal : Desk.muted
        }
        Text {
            anchors {
                left: leading.right; leftMargin: 8
                right: trailing.left; rightMargin: 3
                verticalCenter: parent.verticalCenter
            }
            text: field.text
            font.family: Desk.fontFamily; font.pixelSize: 13
            color: field.value ? Desk.ink : Desk.muted
            elide: Text.ElideRight
        }
        Icon {
            id: trailing
            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
            name: "chevron-down"
            rotation: calendar.visible ? 180 : 0
            Behavior on rotation { enabled: Desk.motion; NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            size: 14
            color: calendar.visible ? Desk.teal : Desk.muted
        }
    }

    component CalendarButton: AbstractButton {
        id: action
        height: 32
        width: 32
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: Rectangle {
            color: action.down ? Desk.tint(Desk.teal, .18) : action.hovered ? Desk.soft : "transparent"
            radius: 7
        }
        contentItem: Text {
            text: action.text
            font.family: Desk.fontFamily; font.pixelSize: 13
            color: Desk.teal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component MonthArrow: CalendarButton {
        id: arrow
        required property int months
        Accessible.name: months < 0 ? (months === -12 ? qsTr("上一年") : qsTr("上个月")) : (months === 12 ? qsTr("下一年") : qsTr("下个月"))
        onClicked: calendar.shiftMonth(months)
        contentItem: Item {
            Row {
                anchors.centerIn: parent
                spacing: -10
                Repeater {
                    model: Math.abs(arrow.months) === 12 ? 2 : 1
                    Icon {
                        name: arrow.months < 0 ? "chevron-left" : "chevron-right"
                        size: 16
                        color: arrow.hovered ? Desk.teal : Desk.secondary
                    }
                }
            }
        }
    }

    Popup {
        id: calendar
        width: 290
        // Geometry must be available before the day delegates are created.
        height: 2 * padding + 32 + 32 + 6 * 35 + 44
        padding: 12
        margins: 8
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
        property date cursor: new Date()
        readonly property string cursorIso: Qt.formatDate(cursor, "yyyy-MM-dd")
        readonly property date first: offset(cursor, 1 - cursor.getDate())
        readonly property int leadingDays: (first.getDay() + 6) % 7

        // Use local noon so a date never shifts when crossing a DST boundary.
        function offset(base, days) {
            const d = new Date(base.getTime())
            d.setDate(d.getDate() + days)
            return d
        }
        function shiftMonth(months) {
            const d = new Date(first.getTime())
            d.setMonth(d.getMonth() + months + 1, 0)
            d.setDate(Math.min(d.getDate(), cursor.getDate()))
            if (d.getFullYear() > 0 && d.getFullYear() <= 9999)
                cursor = d
        }
        function choose(iso) {
            if (field.latestDate && iso > field.latestDate) return
            calendar.close()
            field.picked(iso)
        }
        onAboutToShow: {
            cursor = new Date((field.value || field.today) + "T12:00:00")
            const top = field.mapToItem(null, 0, 0).y
            const below = field.Overlay.overlay.height - top - field.height
            y = below < height + 14 && top > below ? -height - 6 : field.height + 6
        }
        onOpened: contentItem.forceActiveFocus()

        background: Rectangle {
            color: Desk.surface
            border.color: Desk.outline
            radius: 14
        }
        contentItem: Column {
            focus: true
            Keys.onPressed: event => {
                const step = event.modifiers & Qt.ControlModifier ? 12 : 1
                switch (event.key) {
                case Qt.Key_Left: calendar.cursor = calendar.offset(calendar.cursor, -1); break
                case Qt.Key_Right: calendar.cursor = calendar.offset(calendar.cursor, 1); break
                case Qt.Key_Up: calendar.cursor = calendar.offset(calendar.cursor, -7); break
                case Qt.Key_Down: calendar.cursor = calendar.offset(calendar.cursor, 7); break
                case Qt.Key_PageUp: calendar.shiftMonth(-step); break
                case Qt.Key_PageDown: calendar.shiftMonth(step); break
                case Qt.Key_Home: calendar.cursor = new Date(field.today + "T12:00:00"); break
                case Qt.Key_Delete: if (field.allowEmpty) calendar.choose(""); break
                case Qt.Key_Return:
                case Qt.Key_Enter:
                case Qt.Key_Space: calendar.choose(calendar.cursorIso); break
                default: return
                }
                event.accepted = true
            }
            Row {
                MonthArrow { months: -12 }
                MonthArrow { months: -1 }
                Text {
                    width: 138
                    height: 32
                    text: calendar.cursor.toLocaleDateString(Desk.locale, qsTr("yyyy年M月"))
                    color: Desk.ink
                    font { family: Desk.fontFamily; pixelSize: 14; weight: Font.DemiBold }
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                MonthArrow { months: 1 }
                MonthArrow { months: 12 }
            }
            Row {
                Repeater {
                    model: Desk.english ? ["Mon","Tue","Wed","Thu","Fri","Sat","Sun"] : ["一", "二", "三", "四", "五", "六", "日"]
                    Text {
                        required property string modelData
                        width: 38
                        height: 32
                        color: Desk.muted
                        font.family: Desk.fontFamily; font.pixelSize: 12
                        text: modelData
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
            }
            Grid {
                columns: 7
                height: 6 * 35
                Repeater {
                    model: calendar.visible ? 42 : 0
                    AbstractButton {
                        id: day
                        required property int index
                        readonly property date stamp: calendar.offset(calendar.first, index - calendar.leadingDays)
                        readonly property string iso: Qt.formatDate(stamp, "yyyy-MM-dd")
                        readonly property bool selected: iso === field.value
                        readonly property bool current: iso === field.today
                        enabled: !field.latestDate || iso <= field.latestDate
                        opacity: enabled ? 1 : .32
                        width: 38
                        height: 35
                        hoverEnabled: true
                        focusPolicy: Qt.NoFocus
                        Accessible.name: iso
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        onClicked: calendar.choose(iso)
                        background: Item {
                            Rectangle {
                                anchors.centerIn: parent
                                width: 32
                                height: 32
                                radius: 16
                                color: day.selected ? Desk.primary : day.hovered ? Desk.soft : "transparent"
                                border.color: day.iso === calendar.cursorIso ? Desk.teal : "transparent"
                                Rectangle {
                                    visible: day.current
                                    anchors { bottom: parent.bottom; bottomMargin: 3; horizontalCenter: parent.horizontalCenter }
                                    width: 4
                                    height: 4
                                    radius: 2
                                    color: day.selected ? Desk.primaryText : Desk.teal
                                }
                            }
                        }
                        contentItem: Text {
                            text: day.stamp.getDate()
                            color: day.selected ? Desk.primaryText : day.current ? Desk.teal
                                 : day.stamp.getMonth() === calendar.cursor.getMonth() ? Desk.ink : Desk.muted
                            font.weight: day.current || day.selected ? Font.DemiBold : Font.Normal
                            font.family: Desk.fontFamily; font.pixelSize: 13
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                }
            }
            Item {
                width: 266
                height: 44
                Rectangle { y: 5; width: parent.width; height: 1; color: Desk.edge }
                CalendarButton {
                    visible: field.allowEmpty
                    anchors { left: parent.left; bottom: parent.bottom }
                    width: 58
                    text: qsTr("清除")
                    onClicked: calendar.choose("")
                }
                CalendarButton {
                    anchors { right: parent.right; bottom: parent.bottom }
                    width: 58
                    text: qsTr("今天")
                    onClicked: calendar.choose(field.today)
                }
            }
        }
    }
}
