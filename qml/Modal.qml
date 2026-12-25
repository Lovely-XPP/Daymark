import QtQuick
import QtQuick.Controls

Popup {
    id: dialog
    parent: Overlay.overlay
    anchors.centerIn: parent
    padding: 24; margins: 8
    modal: true; focus: true
    closePolicy: Popup.CloseOnEscape
    background: Rectangle { radius:18; color:Desk.surface; border.color:Desk.edge }
    Overlay.modal: Rectangle { radius:Window.visibility===Window.Maximized?0:13; color:Desk.dark?"#93050811":"#59304356" }
    enter: Transition {
        enabled:Desk.motion
        OpacityAnimator { from:0; to:1; duration:125 }
        ScaleAnimator { from:0.98; to:1; duration:155; easing.type:Easing.OutCubic }
    }
}
