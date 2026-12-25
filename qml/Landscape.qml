pragma ComponentBehavior: Bound

import QtQuick

Item {
    id: scene
    property bool tall: false
    // The main illustration is a cached texture. Animate only small overlays while in use.
    property bool foreground: Window.active && Window.visibility !== Window.Minimized
    readonly property bool animate: visible && Desk.backgroundMotion && foreground && !(Window.window && Window.window.systemMoving)
    // Do not pause a render-thread animation before its first frame.
    property bool started:false
    onAnimateChanged:if (animate) started=true
    Component.onCompleted:if (animate) started=true
    readonly property real sx: width/(tall ? 440 : 1200)
    readonly property real sy: height/(tall ? 580 : 156)
    Image {
        anchors.fill:parent; sourceSize:scene.tall ? Qt.size(880,1160) : Qt.size(2400,312)
        source:"image://scenery/"+Desk.theme.key+(scene.tall?"/tall":"/wide")
        mipmap:true
    }
    Repeater {
        model:3
        Item {
            id: cloud
            required property int index
            x:(scene.tall ? [36,292,141] : [557,954,812])[index]*scene.sx
            y:(scene.tall ? [243,311,347] : [24,10,55])[index]*scene.sy
            Image {
                id: vapor
                source:"qrc:/assets/cloud.svg"; sourceSize:Qt.size(288,48)
                width:[86,119,137][cloud.index]*scene.sx; height:width*.164
                opacity:(Desk.dark ? .15 : .58)-cloud.index*.035
                SequentialAnimation on x {
                    running:scene.started; paused:scene.started && !scene.animate
                    loops:Animation.Infinite
                    XAnimator { from:0; to:26; duration:9700+cloud.index*2300; easing.type:Easing.InOutSine }
                    XAnimator { from:26; to:0; duration:9700+cloud.index*2300; easing.type:Easing.InOutSine }
                }
            }
        }
    }
    Repeater {
        model:4
        Rectangle {
            id: glint
            required property int index
            x:((scene.tall ? 266 : 894)+[4,-10,7,-1][index])*scene.sx-width/2
            y:(scene.tall ? 498+index*17 : 113+index*9.4)*scene.sy
            width:(scene.tall ? 17+index*8 : 12+index*6)*scene.sx; height:scene.tall ? 2.6 : 1.8; radius:1
            color:"#fff4cf"; opacity:.55
            SequentialAnimation on opacity {
                running:scene.started; paused:scene.started && !scene.animate; loops:Animation.Infinite
                OpacityAnimator { from:.48; to:1; duration:850+glint.index*320; easing.type:Easing.InOutSine }
                OpacityAnimator { from:1; to:.48; duration:850+glint.index*320; easing.type:Easing.InOutSine }
            }
        }
    }
    Item {
        x:(scene.tall ? 152 : 842)*scene.sx; y:(scene.tall ? 505 : 128)*scene.sy
        Item {
            SequentialAnimation on x {
                running:scene.started; paused:scene.started && !scene.animate; loops:Animation.Infinite
                XAnimator { from:0; to:scene.tall ? 54 : 33; duration:16500; easing.type:Easing.InOutSine }
                XAnimator { from:scene.tall ? 54 : 33; to:0; duration:16500; easing.type:Easing.InOutSine }
            }
            SequentialAnimation on y {
                running:scene.started; paused:scene.started && !scene.animate; loops:Animation.Infinite
                YAnimator { from:0; to:1.65; duration:1860; easing.type:Easing.InOutSine }
                YAnimator { from:1.65; to:0; duration:1860; easing.type:Easing.InOutSine }
            }
            Image {
                id: sail
                x:-width/2; y:-height*.696
                height:(scene.tall ? 67 : 44)*scene.sy; width:height*.696
                sourceSize:Qt.size(144,207); source:"qrc:/assets/sail.svg"; mipmap:true
                SequentialAnimation on rotation {
                    running:scene.started; paused:scene.started && !scene.animate; loops:Animation.Infinite
                    RotationAnimator { from:-2; to:2; duration:2050; easing.type:Easing.InOutSine }
                    RotationAnimator { from:2; to:-2; duration:2050; easing.type:Easing.InOutSine }
                }
            }
        }
    }
}
