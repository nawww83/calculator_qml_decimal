import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Window 2.15
import QtQml 2.15
import QtQuick.Layouts 1.15

import AppCoreBackend 1.0
import operation.enums 1.0 as Operations

import "global_vars.js" as Global

Window {
    id: root
    width: 760

    // Высота окна в свёрнутом состоянии и высота выдвижных панелей.
    readonly property int collapsedHeight: 334
    readonly property int keypadHeight: 236
    readonly property int rareOpsHeight: 58
    readonly property int historyHeight: 190

    // Клавиатура и редкие операции выдвигаются внутри окна.
    property bool keypadOpen: false
    property real keypadReveal: keypadOpen ? keypadHeight : 0

    property bool rareOpsOpen: false
    property real rareOpsReveal: rareOpsOpen ? rareOpsHeight : 0

    // История операций: выдвижная панель внизу окна, под экранной клавиатурой.
    property bool historyOpen: false
    property real historyReveal: historyOpen ? historyHeight : 0

    // Пока панель открыта или ещё доигрывает анимация закрытия, окно
    // остаётся развёрнутым. Размер окна меняется один раз на переключение,
    // а не на каждом кадре анимации: частые нативные resize дают рывки,
    // особенно через композитор Windows/X11.
    readonly property bool keypadShown: keypadOpen || keypadReveal > 0
    readonly property bool rareOpsShown: rareOpsOpen || rareOpsReveal > 0
    readonly property bool historyShown: historyOpen || historyReveal > 0
    readonly property int targetHeight: collapsedHeight
                                       + (rareOpsShown ? rareOpsHeight : 0)
                                       + (keypadShown ? keypadHeight : 0)
                                       + (historyShown ? historyHeight : 0)

    Behavior on keypadReveal {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    Behavior on rareOpsReveal {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    Behavior on historyReveal {
        NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
    }

    // Предел задаём сразу максимальный: тогда при открытии панели WM не
    // обрезает новый height старым лимитом, а размер окна меняется одним
    // присваиванием (один нативный resize за переключение).
    height: targetHeight
    maximumHeight: collapsedHeight + keypadHeight + rareOpsHeight + historyHeight
    maximumWidth: width
    minimumHeight: collapsedHeight
    minimumWidth: width

    visible: true
    color: "#202428"
    title: qsTr("Decimal калькулятор 128-bit, version " + Global.APP_VERSION)

    // --- Оформление «бухгалтерского» настольного калькулятора ---------------

    readonly property string uiFont: Qt.platform.os === "windows" ? "Segoe UI"
                                                                 : "Noto Sans"
    readonly property string monoFont: Qt.platform.os === "windows" ? "Consolas"
                                                                     : "Noto Sans Mono"
    readonly property string lcdFont: Qt.platform.os === "windows" ? "Lucida Console"
                                                                    : "Noto Sans Mono"

    // Индикатор памяти в дисплее. Само число хранит AppCore — с полной
    // точностью, а не в виде округленного текста на экране.
    readonly property bool memoryUsed: AppCore.memoryUsed
    readonly property string memoryValue: AppCore.memoryText
    // Доступность кнопки факторизации (управляется из AppCore).
    property bool factorAvailable: true
    // Признак того, что текст поля ввода меняет само приложение, а не пользователь.
    property bool inputIsSynced: false

    // Привязываемся напрямую к свойству C++
    property int userWidth: AppCore.userDisplayWidth
    readonly property int roundingMode: AppCore.roundingMode

    // Крупные цифры автоматически уменьшаются, чтобы длинное число
    // целиком помещалось на ЖК-экране.
    readonly property int displayFontSize: {
        var n = input.text.length
        return n > 32 ? 19 : n > 26 ? 22 : n > 20 ? 26 : 32
    }

    // Реактивное свойство: пересчитывается АВТОМАТИЧЕСКИ при изменении userWidth
    readonly property var decimalRegEx: {
        var pattern = "^[-]?([1-9]\\d{0,2}(\\s?\\d{0,3})*|0)([.,]\\d{0," + userWidth + "})?$"
        if (userWidth < 1) {
            pattern = "^[-]?([1-9]\\d{0,2}(\\s?\\d{0,3})*|0)?$"
        }
        return new RegExp(pattern);
    }

    Connections {
        target: AppCore

        function onClearInputField() {
            root.inputIsSynced = true
            input.text = ""
            root.inputIsSynced = false
        }

        function onSetInput(val) {
            root.inputIsSynced = true
            input.text = thousandSeparator(val)
            input.cursorPosition = input.text.length
            root.inputIsSynced = false
        }

        function onSetEnableFactorButton(val) {
            root.factorAvailable = val
        }

        function onShowTempResult(val, is_number) {
            temp_result.isFactorNote = false
            temp_result.isError = !is_number; // Выставляем флаг
            if (is_number) {
                temp_result.text = " " + thousandSeparator(val);
            } else {
                temp_result.text = " " + val;
            }
        }

        function onShowFactorResult(val) {
            temp_result.isError = false
            temp_result.isFactorNote = true
            temp_result.text = " " + val
        }

        function onShowCurrentOperation(operation) {
            current_operation.text = " " + operation
        }

        function onClearTempResult() {
            temp_result.isFactorNote = false
            temp_result.text = ""
        }

        function onClearCurrentOperation() {
            current_operation.text = ""
        }
    }

    // Разделитель триад: узкий пробел, чтобы группы цифр не расползались
    // на ширину полноценного моноширинного знака.
    readonly property string groupSeparator: "\u2004"

    function thousandSeparator(inp){
        inp = inp.replace(/\s/g, "")
        var idx = inp.indexOf(",")
        if (idx === -1)
            return inp.replace(/(\d)(?=(\d{3})+(?!\d))/g, "$1" + groupSeparator)
        else
            return inp.substring(0, idx).replace(/(\d)(?=(\d{3})+(?!\d))/g, "$1" + groupSeparator)
                   + inp.substring(idx)
    }

    function setToMemory(val){
        AppCore.memoryStore(val)
    }

    // Цвет строки истории операций по её типу.
    function historyColor(kind) {
        switch (kind) {
        case "request":  return "#1a7f37" // зелёный: исходящий запрос
        case "response": return "#0b57d0" // синий: ответ
        case "error":    return "#c62828" // красный: ошибка
        case "warning":  return "#b26a00" // оранжевый: предупреждение
        default:         return "#666666" // серый: информация
        }
    }

    // --- Ввод с выдвижной экранной клавиатуры ---------------------------

    function appendCharacter(ch) {
        var text = input.text
        var pos = (input.activeFocus && input.cursorPosition >= 0)
                ? input.cursorPosition : text.length

        if (ch >= "0" && ch <= "9") {
            // Не даём набрать "05": одиночный ноль заменяем цифрой.
            if (text === "0") {
                text = ""
                pos = 0
            } else if (text === "-0") {
                text = "-"
                pos = 1
            }
        }

        var candidate = text.substring(0, pos) + ch + text.substring(pos)
        if (!decimalRegEx.test(candidate))
            return

        setInputText(candidate, pos + 1)
    }

    // Пара нулей — привычная клавиша бухгалтерских калькуляторов.
    function appendDoubleZero() {
        var text = input.text
        var pos = (input.activeFocus && input.cursorPosition >= 0)
                ? input.cursorPosition : text.length

        // Ведущих нулей не набираем: пустой ввод и "0" остаются нулём.
        if (text === "" || text === "0" || text === "-0")
            return

        var candidate = text.substring(0, pos) + "00" + text.substring(pos)
        if (!decimalRegEx.test(candidate))
            return

        setInputText(candidate, pos + 2)
    }

    function appendDecimalSeparator() {
        insertDecimalCommaAtCursor()
    }

    function insertDecimalCommaAtCursor() {
        var text = input.text
        if (text.indexOf(",") >= 0 || text.indexOf(".") >= 0)
            return false

        var hasSelection = input.activeFocus && input.selectionStart !== input.selectionEnd
        var start = (input.activeFocus && input.selectionStart >= 0)
                ? input.selectionStart : text.length
        var end = (hasSelection && input.selectionEnd >= 0)
                ? input.selectionEnd : start
        if (start > end) {
            var tmp = start
            start = end
            end = tmp
        }

        var before = text.substring(0, start)
        var after = text.substring(end)

        // Разделитель без целой части: подставляем ведущий ноль.
        if (before === "") {
            before = "0"
        } else if (before === "-") {
            before = "-0"
        }

        var candidate = before + "," + after
        if (!decimalRegEx.test(candidate))
            return false

        setInputText(candidate, before.length + 1)
        return true
    }

    // Нормализует текст поля ввода (точка -> запятая, разделители тысяч),
    // сохраняя позицию курсора и выделение при редактировании в середине.
    function normalizeInputText() {
        var raw = input.text
        var normalized = raw
        if (normalized.indexOf(",") < 0 && normalized.indexOf(".") >= 0)
            normalized = normalized.replace(/\./g, ",")

        var formatted = thousandSeparator(normalized)
        if (formatted === raw)
            return

        var caret = (input.activeFocus && input.cursorPosition >= 0)
                ? input.cursorPosition : raw.length
        var selStart = (input.activeFocus && input.selectionStart >= 0)
                ? input.selectionStart : caret
        var selEnd = (input.activeFocus && input.selectionEnd >= 0)
                ? input.selectionEnd : caret

        var caretSymbols = raw.substring(0, caret).replace(/\s/g, "").length
        var selStartSymbols = raw.substring(0, selStart).replace(/\s/g, "").length
        var selEndSymbols = raw.substring(0, selEnd).replace(/\s/g, "").length

        root.inputIsSynced = true
        input.text = formatted
        input.cursorPosition = positionAfterSymbols(formatted, caretSymbols)
        input.selectionStart = positionAfterSymbols(formatted, selStartSymbols)
        input.selectionEnd = positionAfterSymbols(formatted, selEndSymbols)
        root.inputIsSynced = false
    }

    function removeLastCharacter() {
        var text = input.text
        var selectionStart = input.selectionStart
        var selectionEnd = input.selectionEnd

        // Если выделен фрагмент — удаляем его.
        if (input.activeFocus && selectionStart !== selectionEnd) {
            setInputText(text.substring(0, selectionStart) + text.substring(selectionEnd),
                         selectionStart)
            return
        }

        var pos = (input.activeFocus && input.cursorPosition >= 0)
                ? input.cursorPosition : text.length
        if (pos <= 0)
            return

        var candidate = text.substring(0, pos - 1) + text.substring(pos)
        // После удаления слева от разделителя не должно остаться пустой целой части.
        if (candidate.charAt(0) === ",")
            candidate = "0" + candidate
        else if (candidate.substring(0, 2) === "-,")
            candidate = "-0" + candidate.substring(1)
        candidate = candidate.replace(/^(-?)0+(?=\d)/, "$1")

        setInputText(candidate, pos - 1)
    }

    // Записывает текст, расставляет разделители тысяч и сохраняет позицию курсора.
    function setInputText(value, caret) {
        var symbolsBeforeCaret = value.substring(0, caret).replace(/\s/g, "").length
        var formatted = thousandSeparator(value)
        input.text = formatted
        input.cursorPosition = positionAfterSymbols(formatted, symbolsBeforeCaret)
    }

    function positionAfterSymbols(value, count) {
        if (count <= 0)
            return 0
        var seen = 0
        for (var i = 0; i < value.length; ++i) {
            if (!/\s/.test(value.charAt(i)))
                ++seen
            if (seen === count)
                return i + 1
        }
        return value.length
    }

    // Корпус прибора: тёмный пластик с мягким верхним бликом.
    Rectangle {
        anchors.fill: parent
        radius: 10
        border.width: 1
        border.color: "#15181b"
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#3d434a" }
            GradientStop { position: 0.45; color: "#2e3339" }
            GradientStop { position: 1.0; color: "#24282d" }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 1
            height: 2
            radius: 2
            color: "#ffffff"
            opacity: 0.10
        }
    }

    // Клавиша в стиле бумажного диалога настроек.
    component DialogKey: Button {
        id: dialogKey
        implicitWidth: 92
        implicitHeight: 30
        focusPolicy: Qt.NoFocus

        contentItem: Text {
            text: dialogKey.text
            font.pixelSize: 12
            color: "#3a352c"
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        background: Rectangle {
            radius: 5
            color: dialogKey.down ? "#ddd3ba"
                   : (dialogKey.hovered ? "#ece4d1" : "#f9f5ea")
            border.width: 1
            border.color: "#b9b09a"
        }
    }

    Dialog {
        id: dialog
        title: qsTr("Точность отображения")
        modal: true
        width: 360
        padding: 16
        x: Math.round((root.width - width) / 2)
        y: Math.round((root.height - height) / 2)
        closePolicy: Popup.CloseOnEscape
        header: null
        footer: null

        background: Rectangle {
            color: "#f4f1e7"
            radius: 10
            border.width: 1
            border.color: "#8d8778"
        }

        contentItem: ColumnLayout {
            spacing: 10

            Text {
                text: qsTr("Точность отображения")
                font.pixelSize: 15
                font.bold: true
                color: "#3a352c"
            }

            Text {
                text: qsTr("Количество знаков после запятой (0–18)")
                font.pixelSize: 12
                color: "#5c5546"
            }

            TextField {
                id: newDecimalWidthInput
                Layout.fillWidth: true
                font.pixelSize: 15
                placeholderText: qsTr("от 0 до 18")
                validator: RegularExpressionValidator { regularExpression: /^(1[0-8]|[0-9])$/ }
                Keys.onReturnPressed: dialog.accept()

                background: Rectangle {
                    color: "#fffdf6"
                    radius: 4
                    border.width: 1
                    border.color: "#b9b09a"
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8

                Item { Layout.fillWidth: true }

                DialogKey {
                    text: qsTr("Отмена")
                    onClicked: dialog.reject()
                }

                DialogKey {
                    text: "OK"
                    onClicked: dialog.accept()
                }
            }
        }

        onAccepted: {
            var value = parseInt(newDecimalWidthInput.text, 10)
            if (!isNaN(value))
                AppCore.change_decimal_width(value)
        }
        onOpened: {
            newDecimalWidthInput.text = root.userWidth
            newDecimalWidthInput.focus = true
        }
        onClosed: input.forceActiveFocus()
    }

    // Подсказка «клавиша + описание». Клавиша рисуется в рамке — так подсказка
    // читается как клавиатурное сочетание, а не как строка текста.
    component Hint: RowLayout {
        id: hint
        property string key: ""
        property string description: ""
        spacing: 6

        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            implicitWidth: Math.max(20, keyText.implicitWidth + 10)
            implicitHeight: keyText.implicitHeight + 4
            radius: 3
            color: "#4b535b"
            border.width: 1
            border.color: "#2a2f34"

            Text {
                id: keyText
                anchors.centerIn: parent
                text: hint.key
                font.family: root.monoFont
                font.pixelSize: 12
                font.bold: true
                color: "#eef2f5"
            }
        }

        Text {
            Layout.alignment: Qt.AlignVCenter
            text: hint.description
            font.pixelSize: 12
            color: "#c2cad0"
        }
    }

    // Объёмная клавиша калькулятора. Роль задаёт цвет и «характер» клавиши.
    component CalcKey: Button {
        id: key

        property string role: "digit"       // digit | digitAlt | operator | memory | clear | equal | accent | function
        property bool compact: false        // мелкая клавиша функционального ряда
        property string hint: ""

        readonly property bool lightFace: role === "digit" || role === "digitAlt"
        readonly property bool active: checkable && checked

        readonly property color faceTop: {
            switch (role) {
            case "digit":    return "#fbfaf4"
            case "digitAlt": return "#e9e5d8"
            case "operator": return "#8e98a2"
            case "memory":   return "#6d7884"
            case "clear":    return "#c95f45"
            case "equal":    return "#3d8a66"
            case "accent":   return "#b98b32"
            default:         return "#4e565e"
            }
        }

        readonly property color faceBottom: {
            switch (role) {
            case "digit":    return "#dedacd"
            case "digitAlt": return "#cec9ba"
            case "operator": return "#6c7681"
            case "memory":   return "#525c66"
            case "clear":    return "#a8472f"
            case "equal":    return "#2a664a"
            case "accent":   return "#946c22"
            default:         return "#3b4249"
            }
        }

        readonly property color faceBorder: {
            switch (role) {
            case "digit":    return "#b3afa2"
            case "digitAlt": return "#a8a395"
            case "operator": return "#4c545c"
            case "memory":   return "#3e474f"
            case "clear":    return "#7e3220"
            case "equal":    return "#1f4f39"
            case "accent":   return "#6d4e14"
            default:         return "#262b30"
            }
        }

        readonly property color faceText: lightFace ? "#22262a" : "#f2f6f8"

        // Множитель размера надписи для отдельных клавиш (например, eˣ).
        property real textScale: 1.0
        // Разметка надписи для клавиш со своим начертанием (например, e<sup>x</sup>).
        property bool richText: false

        text: ""
        focusPolicy: Qt.NoFocus
        padding: 0
        opacity: enabled ? 1.0 : 0.4
        scale: down ? 0.975 : 1.0

        Layout.preferredWidth: 0
        Layout.fillWidth: true
        Layout.fillHeight: true

        Behavior on scale { NumberAnimation { duration: 60; easing.type: Easing.OutQuad } }

        ToolTip.visible: hovered && hint !== ""
        ToolTip.text: hint
        ToolTip.delay: 600

        contentItem: Text {
            text: key.text
            textFormat: key.richText ? Text.RichText : Text.PlainText
            font.family: root.uiFont
            font.pixelSize: (key.compact ? 16 : (key.text.length > 3 ? 18 : 23))
                            * key.textScale
            font.weight: key.lightFace ? Font.Normal : Font.DemiBold
            color: key.active ? "#ffd98a" : key.faceText
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: 6
            border.width: key.active ? 2 : 1
            border.color: key.active ? "#c9a227" : key.faceBorder
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: key.down ? Qt.darker(key.faceBottom, 1.10) : key.faceTop
                }
                GradientStop {
                    position: 0.55
                    color: key.down ? Qt.darker(key.faceBottom, 1.18) : key.faceBottom
                }
                GradientStop {
                    position: 1.0
                    color: key.down ? Qt.darker(key.faceBottom, 1.24)
                                    : Qt.darker(key.faceBottom, 1.10)
                }
            }

            // Верхний блик и нижняя тень создают ощущение выпуклой клавиши.
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 1
                height: 1
                radius: 1
                color: "#ffffff"
                opacity: key.lightFace ? 0.8 : 0.25
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 1
                height: 2
                radius: 1
                color: "#000000"
                opacity: 0.14
            }
        }
    }

    ColumnLayout {
        id: mainPanel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: root.collapsedHeight + Math.round(root.rareOpsReveal)
        spacing: 8

        // Шильдик прибора.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.topMargin: 10
            spacing: 8

            Text {
                text: "DECIMAL 128"
                font.family: root.uiFont
                font.pixelSize: 12
                font.bold: true
                font.letterSpacing: 2.0
                color: "#c6cfd6"
            }

            // Индикатор питания — маленький зелёный светодиод.
            Rectangle {
                Layout.alignment: Qt.AlignVCenter
                width: 7
                height: 7
                radius: 3.5
                color: "#84ca6e"
                border.width: 1
                border.color: "#3c5c34"

                Rectangle {
                    anchors.centerIn: parent
                    width: 13
                    height: 13
                    radius: 6.5
                    color: "#84ca6e"
                    opacity: 0.16
                }
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "FINANCIAL DESK CALCULATOR"
                font.family: root.uiFont
                font.pixelSize: 10
                font.letterSpacing: 1.1
                color: "#8e99a2"
            }
        }

        // ЖК-дисплей в утопленном тёмном безеле.
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.preferredHeight: 100
            radius: 10
            color: "#15181b"
            border.width: 1
            border.color: "#0b0d0f"

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 1
                height: 2
                radius: 2
                color: "#ffffff"
                opacity: 0.05
            }

            Rectangle {
                id: lcd
                anchors.fill: parent
                anchors.margins: 7
                radius: 5
                border.width: 1
                border.color: "#6e7d63"
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#d3dfc8" }
                    GradientStop { position: 0.55; color: "#c4d3b8" }
                    GradientStop { position: 1.0; color: "#b6c7a9" }
                }

                // Блик стекла.
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 2
                    height: parent.height * 0.45
                    radius: 4
                    opacity: 0.18
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#ffffff" }
                        GradientStop { position: 1.0; color: "transparent" }
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 0

                    // Строка индикаторов: память, точность, текущая операция.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            implicitWidth: 20
                            implicitHeight: 16
                            radius: 2
                            color: root.memoryUsed ? "#26402a" : "transparent"
                            border.width: 1
                            border.color: "#6b7d63"

                            Text {
                                anchors.centerIn: parent
                                text: "M"
                                font.family: root.monoFont
                                font.pixelSize: 10
                                font.bold: true
                                color: root.memoryUsed ? "#dcebd2" : "#435540"
                            }

                            MouseArea {
                                id: memoryMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                acceptedButtons: Qt.NoButton
                            }

                            ToolTip.visible: memoryMouse.containsMouse && root.memoryUsed
                            ToolTip.text: qsTr("Память: ") + root.memoryValue
                            ToolTip.delay: 400
                        }

                        // Индикатор точности одновременно служит кнопкой:
                        // клик по нему открывает выбор знаков после запятой.
                        Rectangle {
                            implicitWidth: decLabel.implicitWidth + 10
                            implicitHeight: 16
                            radius: 2
                            color: decMouse.containsMouse ? "#3d5539" : "transparent"
                            border.width: 1
                            border.color: "#6b7d63"

                            Text {
                                id: decLabel
                                anchors.centerIn: parent
                                text: "DEC " + root.userWidth
                                font.family: root.monoFont
                                font.pixelSize: 11
                                color: decMouse.containsMouse ? "#dcebd2" : "#354a32"
                            }

                            MouseArea {
                                id: decMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: dialog.open()
                            }

                            ToolTip.visible: decMouse.containsMouse
                            ToolTip.text: qsTr("Точность отображения: знаков после запятой")
                            ToolTip.delay: 500
                        }

                        // Переключатель режимов округления как на бухгалтерском калькуляторе:
                        // ↓ — отбрасывание, 5/4 — математическое, ↑ — вверх от нуля.
                        Row {
                            spacing: 2
                            Layout.alignment: Qt.AlignVCenter

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: "ROUND"
                                font.family: root.monoFont
                                font.pixelSize: 9
                                color: "#354a32"
                            }

                            Repeater {
                                model: [
                                    { mode: 0, label: "\u2193",
                                      hint: qsTr("Округление с отбрасыванием (к нулю)") },
                                    { mode: 1, label: "5/4",
                                      hint: qsTr("Математическое округление (5/4)") },
                                    { mode: 2, label: "\u2191",
                                      hint: qsTr("Округление вверх (от нуля)") }
                                ]

                                delegate: Rectangle {
                                    width: modelData.label.length > 1 ? 32 : 20
                                    height: 16
                                    radius: 2
                                    color: root.roundingMode === modelData.mode
                                           ? "#3d5539" : "transparent"
                                    border.width: 1
                                    border.color: "#6b7d63"

                                    Text {
                                        anchors.centerIn: parent
                                        text: modelData.label
                                        font.family: root.monoFont
                                        font.pixelSize: modelData.label.length > 1 ? 9 : 10
                                        font.bold: root.roundingMode === modelData.mode
                                        color: root.roundingMode === modelData.mode
                                               ? "#dcebd2" : "#354a32"
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        ToolTip.visible: containsMouse
                                        ToolTip.text: modelData.hint
                                        ToolTip.delay: 500
                                        onClicked: {
                                            AppCore.setRoundingMode(modelData.mode, input.text)
                                            input.forceActiveFocus()
                                        }
                                    }
                                }
                            }
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            id: current_operation
                            text: ""
                            font.family: root.monoFont
                            font.pixelSize: 12
                            color: "#3d5539"
                        }
                    }

                    TextField {
                        id: input
                        text: ""
                        font.family: root.lcdFont
                        font.pixelSize: root.displayFontSize
                        font.weight: Font.Medium
                        font.letterSpacing: 1
                        color: "#1c3320"
                        horizontalAlignment: TextInput.AlignRight
                        verticalAlignment: TextInput.AlignVCenter
                        selectByMouse: true
                        selectionColor: "#7fa27a"
                        selectedTextColor: "#10200f"
                        placeholderText: "0"
                        placeholderTextColor: "#7d917a"
                        padding: 0
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        maximumLength: 80
                        validator: RegularExpressionValidator { regularExpression: root.decimalRegEx }

                        focus: true
                        visible: true

                        background: Item {}

                        // Пользователь начал править число: подсказка о разложении
                        // предыдущего числа больше не относится к содержимому экрана.
                        onTextChanged: {
                            if (!root.inputIsSynced && temp_result.isFactorNote) {
                                temp_result.isFactorNote = false
                                temp_result.text = ""
                            }
                        }

                        Keys.onPressed: event => {
                            // Физическая точка сразу превращается в запятую и
                            // вставляется через ту же проверку, что и экранная клавиша.
                            if (event.key === Qt.Key_Period || event.text === ".") {
                                root.insertDecimalCommaAtCursor()
                                event.accepted = true
                                return
                            }
                            if (event.key === Qt.Key_Plus) {
                                AppCore.process(Operations.OperationEnums.ADD, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_Minus) {
                                AppCore.process(Operations.OperationEnums.SUB, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_Asterisk) {
                                AppCore.process(Operations.OperationEnums.MULT, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_Slash) {
                                AppCore.process(Operations.OperationEnums.DIV, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_AsciiCircum) {
                                AppCore.process(Operations.OperationEnums.POW, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_Underscore) {
                                if (input.text !== "") {
                                    AppCore.process(Operations.OperationEnums.NEGATION, input.text);
                                    event.accepted = true;
                                }
                            }
                            if ((event.key === Qt.Key_Equal) || (event.key === Qt.Key_Return) || (event.key === Qt.Key_Enter)) {
                                AppCore.process(Operations.OperationEnums.EQUAL, input.text);
                                event.accepted = true;
                            }
                            if (event.key === Qt.Key_Escape) {
                                AppCore.process(Operations.OperationEnums.CLEAR_ALL, input.text);
                                event.accepted = true;
                            }
                        }
                        Keys.onReleased: event => {
                            root.normalizeInputText()
                        }
                    }

                    // Нижняя строка ЖК: вспомогательный результат и разрядность.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            id: temp_result
                            text: ""
                            font.family: root.monoFont
                            font.pixelSize: 12
                            elide: Text.ElideRight
                            Layout.fillWidth: true

                            // Создаем внутреннее свойство для отслеживания ошибок
                            property bool isError: false

                            // В строке показано разложение на простые множители.
                            property bool isFactorNote: false

                            // Декларативно привязываем цвет через формулу.
                            // Такая связь является реактивной и никогда не вызовет варнингов.
                            color: isError ? "#8e2f22" : "#3f563b"
                        }

                        Text {
                            text: "128-BIT"
                            font.family: root.monoFont
                            font.pixelSize: 10
                            font.letterSpacing: 0.6
                            color: "#4a5e45"
                        }
                    }
                }
            }
        }

        // Функциональные клавиши: два ряда мелких тёмных клавиш.
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.preferredHeight: 112
            radius: 8
            color: "#2a2f34"
            border.width: 1
            border.color: "#1a1e22"

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 1
                height: 1
                color: "#ffffff"
                opacity: 0.06
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6

                GridLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    columns: 8
                    columnSpacing: 5
                    rowSpacing: 5

                    Repeater {
                        model: [
                            { label: "\u002b", op: Operations.OperationEnums.ADD,
                              textScale: 1.25, hint: qsTr("Сложение") },
                            { label: "\u2212", op: Operations.OperationEnums.SUB,
                              textScale: 1.25, hint: qsTr("Вычитание") },
                            { label: "\u00d7", op: Operations.OperationEnums.MULT,
                              textScale: 1.25, hint: qsTr("Умножение") },
                            { label: "\u00f7", op: Operations.OperationEnums.DIV,
                              textScale: 1.25, hint: qsTr("Деление") },
                            { label: "\u005e", op: Operations.OperationEnums.POW,
                              hint: qsTr("Возведение в степень") },
                            { label: "\u33d1", op: Operations.OperationEnums.LN,
                              hint: qsTr("Натуральный логарифм") },
                            { label: "e<sup>x</sup>", op: Operations.OperationEnums.EXP,
                              textScale: 1.25, richText: true, hint: qsTr("Экспонента") },
                            { label: "C", op: Operations.OperationEnums.CLEAR_ALL, role: "clear",
                              textScale: 1.3, hint: qsTr("Сброс / Остановка расчета") }
                        ]

                        delegate: CalcKey {
                            text: modelData.label
                            role: modelData.role || "operator"
                            compact: true
                            textScale: modelData.textScale || 1.0
                            richText: modelData.richText || false
                            hint: modelData.hint
                            onClicked: AppCore.process(modelData.op, input.text)
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    columns: 8
                    columnSpacing: 5
                    rowSpacing: 5

                    Repeater {
                        model: [
                            { label: "\u221ax", op: Operations.OperationEnums.SQRT,
                              hint: qsTr("Квадратный корень") },
                            { label: "x\u00b2", op: Operations.OperationEnums.SQR,
                              hint: qsTr("Квадрат числа") },
                            { label: "1/x", op: Operations.OperationEnums.RECIPROC,
                              hint: qsTr("Обратное число") },
                            { label: "[x]", op: Operations.OperationEnums.ROUND,
                              hint: qsTr("Округлить до ближайшего целого") },
                            { label: ".99\u2192", op: Operations.OperationEnums.FIX_NINES,
                              hint: qsTr("Схлопнуть машинный хвост девяток") },
                            { label: "MS", action: "memoryStore", role: "memory",
                              hint: qsTr("Положить в память") },
                            { label: "MR", action: "memoryRecall", role: "memory",
                              hint: qsTr("Извлечь из памяти") }
                        ]

                        delegate: CalcKey {
                            text: modelData.label
                            role: modelData.role || "function"
                            compact: true
                            hint: modelData.hint
                            onClicked: {
                                if (modelData.action === "memoryStore")
                                    root.setToMemory(input.text)
                                else if (modelData.action === "memoryRecall")
                                    AppCore.memoryRecall()
                                else
                                    AppCore.process(modelData.op, input.text)
                            }
                        }
                    }

                    // Кнопка «⋯»: показывает и скрывает редкие операции.
                    CalcKey {
                        id: more_btn
                        role: "function"
                        compact: true
                        checkable: true
                        checked: root.rareOpsOpen
                        hint: root.rareOpsOpen ? qsTr("Скрыть редкие операции")
                                               : qsTr("Показать редкие операции")

                        // Три точки рисуем сами: символ «⋯» в некоторых шрифтах
                        // получается слишком мелким и плохо заметен.
                        contentItem: Item {
                            Row {
                                anchors.centerIn: parent
                                spacing: 4

                                Repeater {
                                    model: 3

                                    Rectangle {
                                        width: 4
                                        height: 4
                                        radius: 2
                                        color: more_btn.checked ? "#ffd98a" : "#e8ecef"
                                    }
                                }
                            }
                        }

                        onCheckedChanged: root.rareOpsOpen = checked
                    }
                }
            }
        }

        // Выдвижная панель редких операций: открывается кнопкой «⋯».
        Item {
            id: rareOpsRow
            Layout.fillWidth: true
            Layout.preferredHeight: root.rareOpsReveal
            clip: true

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                height: root.rareOpsHeight
                radius: 8
                color: "#2a2f34"
                border.width: 1
                border.color: "#1a1e22"

                GridLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    columns: 4
                    columnSpacing: 5
                    rowSpacing: 5

                    Repeater {
                        model: [
                            { label: "M\u2081\u2082\u2088", op: Operations.OperationEnums.MAX_INT_VALUE,
                              hint: qsTr("Наибольшее целое число") },
                            { label: "\u03be\u2086\u2084", op: Operations.OperationEnums.RANDINT64,
                              hint: qsTr("Случайное целое 64-битное число") },
                            { label: "\u03be\u2081\u2082\u2088", op: Operations.OperationEnums.RANDINT,
                              hint: qsTr("Случайное целое 128-битное число") },
                            { label: "p\u00b7q", op: Operations.OperationEnums.FACTOR,
                              needsFactor: true,
                              hint: qsTr("Разложить на простые множители целую часть числа") }
                        ]

                        delegate: CalcKey {
                            text: modelData.label
                            role: "function"
                            compact: true
                            hint: modelData.hint
                            enabled: !modelData.needsFactor || root.factorAvailable
                            onClicked: AppCore.process(modelData.op, input.text)
                        }
                    }
                }
            }
        }

        // Пустое место отжимает нижнюю панель к краю окна.
        Item { Layout.fillHeight: true }

        // Нижняя панель: подсказки и ссылка слева, кнопки панелей справа.
        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            Layout.bottomMargin: 6
            Layout.preferredHeight: 46
            radius: 8
            color: "#252a2f"
            border.width: 1
            border.color: "#171a1d"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 8
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 12

                        Hint {
                            key: "Shift+\u2212"
                            description: qsTr("смена знака")
                        }

                        Hint {
                            key: "Esc"
                            description: qsTr("сброс")
                        }

                        Hint {
                            key: "DEC"
                            description: qsTr("точность (клик по DEC)")
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        font.pixelSize: 12
                        color: "#aeb6bd"
                        textFormat: Text.RichText
                        text: "<a href=\"https://github.com/nawww83/calculator_qml_decimal\" style=\"color:#7fb3e0;text-decoration:none\">See github: nawww83</a>"
                        onLinkActivated: link => Qt.openUrlExternally(link)
                        MouseArea {
                            anchors.fill: parent
                            acceptedButtons: Qt.NoButton
                            cursorShape: parent.hoveredLink ? Qt.PointingHandCursor : Qt.ArrowCursor
                        }
                    }
                }

                Row {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6

                    Button {
                        id: historyToggle
                        text: qsTr("История")
                        font.pixelSize: 13
                        padding: 0
                        width: 78
                        height: 28
                        checkable: true
                        checked: root.historyOpen
                        focusPolicy: Qt.NoFocus

                        ToolTip.visible: hovered
                        ToolTip.text: root.historyOpen ? qsTr("Скрыть историю операций")
                                                       : qsTr("Показать историю операций")

                        contentItem: Text {
                            text: historyToggle.text
                            font: historyToggle.font
                            color: historyToggle.checked ? "#1e2a1a" : "#dfe5ea"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 5
                            border.width: 1
                            border.color: historyToggle.checked ? "#5d6f4f" : "#262b30"
                            gradient: Gradient {
                                GradientStop {
                                    position: 0.0
                                    color: historyToggle.checked ? "#c3d3b4" : "#4e565e"
                                }
                                GradientStop {
                                    position: 1.0
                                    color: historyToggle.checked ? "#9db28c" : "#3b4249"
                                }
                            }
                        }

                        onCheckedChanged: {
                            root.historyOpen = checked
                            if (checked)
                                historyView.positionViewAtEnd()
                        }
                    }

                    Button {
                        id: keypadToggle
                        text: "123"
                        font.pixelSize: 14
                        font.bold: true
                        padding: 0
                        width: 48
                        height: 28
                        checkable: true
                        checked: root.keypadOpen
                        focusPolicy: Qt.NoFocus

                        ToolTip.visible: hovered
                        ToolTip.text: root.keypadOpen ? qsTr("Скрыть экранную клавиатуру")
                                                      : qsTr("Показать экранную клавиатуру")

                        // Текст задаём явно: в нажатом состоянии стиль делает его светлым,
                        // и на светло-зелёном фоне «123» пропадает.
                        contentItem: Text {
                            text: keypadToggle.text
                            font: keypadToggle.font
                            color: keypadToggle.checked ? "#1e2a1a" : "#dfe5ea"
                            horizontalAlignment: Text.AlignHCenter
                            verticalAlignment: Text.AlignVCenter
                        }

                        background: Rectangle {
                            radius: 5
                            border.width: 1
                            border.color: keypadToggle.checked ? "#5d6f4f" : "#262b30"
                            gradient: Gradient {
                                GradientStop {
                                    position: 0.0
                                    color: keypadToggle.checked ? "#c3d3b4" : "#4e565e"
                                }
                                GradientStop {
                                    position: 1.0
                                    color: keypadToggle.checked ? "#9db28c" : "#3b4249"
                                }
                            }
                        }

                        onCheckedChanged: root.keypadOpen = checked
                    }
                }
            }
        }
    }

    // Выдвижная экранная клавиатура: цифровой блок, операторы, Backspace и "=".
    Item {
        id: keypad
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.historyShown ? root.historyHeight : 0
        height: root.keypadReveal
        clip: true

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            anchors.topMargin: 1
            height: root.keypadHeight - 2
            radius: 8
            color: "#22262b"
            border.width: 1
            border.color: "#0f1114"

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 1
                height: 1
                color: "#ffffff"
                opacity: 0.06
            }
        }

        GridLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 8
            height: root.keypadHeight - 16
            columns: 5
            columnSpacing: 5
            rowSpacing: 5

            Repeater {
                model: [
                    { label: "7", action: "digit", row: 0, column: 0 },
                    { label: "8", action: "digit", row: 0, column: 1 },
                    { label: "9", action: "digit", row: 0, column: 2 },
                    { label: "\u00f7", action: "div", row: 0, column: 3, role: "operator",
                      textScale: 1.25, hint: qsTr("Деление") },
                    { label: "\u2190", action: "backspace", row: 0, column: 4, role: "operator",
                      hint: qsTr("Удалить символ слева от курсора") },

                    { label: "4", action: "digit", row: 1, column: 0 },
                    { label: "5", action: "digit", row: 1, column: 1 },
                    { label: "6", action: "digit", row: 1, column: 2 },
                    { label: "\u00d7", action: "mul", row: 1, column: 3, role: "operator",
                      textScale: 1.25, hint: qsTr("Умножение") },
                    { label: "C", action: "clear", row: 1, column: 4, role: "clear",
                      textScale: 1.15, hint: qsTr("Сброс / Остановка расчета") },

                    { label: "1", action: "digit", row: 2, column: 0 },
                    { label: "2", action: "digit", row: 2, column: 1 },
                    { label: "3", action: "digit", row: 2, column: 2 },
                    { label: "\u2212", action: "sub", row: 2, column: 3, role: "operator",
                      textScale: 1.25, hint: qsTr("Вычитание") },
                    { label: "=", action: "equal", row: 2, column: 4, rowSpan: 2,
                      role: "equal", hint: qsTr("Равно") },

                    { label: "0", action: "digit", row: 3, column: 0 },
                    { label: "00", action: "doubleZero", row: 3, column: 1, role: "digitAlt",
                      hint: qsTr("Два нуля") },
                    { label: ",", action: "separator", row: 3, column: 2, role: "digitAlt",
                      hint: qsTr("Десятичный разделитель") },
                    { label: "\u002b", action: "add", row: 3, column: 3, role: "operator",
                      textScale: 1.25, hint: qsTr("Сложение") }
                ]

                delegate: CalcKey {
                    id: keypadButton
                    text: modelData.label
                    role: modelData.role || "digit"
                    textScale: modelData.textScale || 1.0
                    hint: modelData.hint || ""
                    Layout.row: modelData.row
                    Layout.column: modelData.column
                    Layout.rowSpan: modelData.rowSpan || 1
                    Layout.columnSpan: modelData.columnSpan || 1

                    onClicked: {
                        switch (modelData.action) {
                        case "backspace":
                            root.removeLastCharacter()
                            break
                        case "separator":
                            root.appendDecimalSeparator()
                            break
                        case "doubleZero":
                            root.appendDoubleZero()
                            break
                        case "equal":
                            AppCore.process(Operations.OperationEnums.EQUAL, input.text)
                            break
                        case "clear":
                            AppCore.process(Operations.OperationEnums.CLEAR_ALL)
                            break
                        case "add":
                            AppCore.process(Operations.OperationEnums.ADD, input.text)
                            break
                        case "sub":
                            AppCore.process(Operations.OperationEnums.SUB, input.text)
                            break
                        case "mul":
                            AppCore.process(Operations.OperationEnums.MULT, input.text)
                            break
                        case "div":
                            AppCore.process(Operations.OperationEnums.DIV, input.text)
                            break
                        default:
                            root.appendCharacter(modelData.label)
                            break
                        }
                    }
                }
            }
        }
    } // keypad

    // Выдвижная панель истории операций в виде бумажного журнала.
    Item {
        id: historyPanel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 0
        height: root.historyReveal
        clip: true

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 1
            anchors.rightMargin: 1
            anchors.topMargin: 1
            height: root.historyHeight - 2
            radius: 8
            color: "#f7f2e4"
            border.width: 1
            border.color: "#a39a83"
        }

        ColumnLayout {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            anchors.topMargin: 10
            height: root.historyHeight - 20
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Label {
                    text: qsTr("ЖУРНАЛ ОПЕРАЦИЙ")
                          + (historyView.count > 0 ? "  (" + historyView.count + ")" : "")
                    font.family: root.monoFont
                    font.pixelSize: 13
                    font.bold: true
                    font.letterSpacing: 0.8
                    color: "#4a4438"
                    Layout.fillWidth: true
                }

                Button {
                    id: clearHistoryButton
                    text: qsTr("Очистить")
                    font.pixelSize: 12
                    padding: 4
                    implicitWidth: 76
                    implicitHeight: 24
                    focusPolicy: Qt.NoFocus
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Очистить историю операций")

                    contentItem: Text {
                        text: clearHistoryButton.text
                        font: clearHistoryButton.font
                        color: "#4a4438"
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }

                    background: Rectangle {
                        radius: 4
                        color: clearHistoryButton.down ? "#e4dbc4"
                               : (clearHistoryButton.hovered ? "#efe8d6" : "transparent")
                        border.width: 1
                        border.color: "#b9b09a"
                    }

                    onClicked: AppCore.clearHistory()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: "#c9c0a9"
            }

            ListView {
                id: historyView
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 4
                boundsBehavior: Flickable.StopAtBounds
                model: AppCore.history
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                onCountChanged: if (root.historyOpen) positionViewAtEnd()

                delegate: Item {
                    id: historyEntry
                    width: historyView.width
                    height: entryLayout.implicitHeight

                    ColumnLayout {
                        id: entryLayout
                        anchors.fill: parent
                        spacing: 1

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Label {
                                text: model.time
                                font.family: root.monoFont
                                font.pixelSize: 11
                                color: "#6f6654"
                            }

                            Label {
                                visible: model.id >= 0
                                text: "[ID: " + model.id + "]"
                                font.family: root.monoFont
                                font.pixelSize: 11
                                color: "#6f6654"
                            }

                            Label {
                                text: model.headline
                                font.family: root.monoFont
                                font.pixelSize: 12
                                color: root.historyColor(model.kind)
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Label {
                                visible: model.duration !== undefined
                                         && model.duration !== ""
                                text: "[" + model.duration + "]"
                                font.family: root.monoFont
                                font.pixelSize: 11
                                color: "#6f6654"
                            }
                        }

                        Label {
                            visible: model.detail !== ""
                            text: model.detail
                            font.family: root.monoFont
                            font.pixelSize: 11
                            color: "#5c5546"
                            wrapMode: Text.WrapAnywhere
                            Layout.fillWidth: true
                        }
                    }
                }

                Label {
                    anchors.centerIn: parent
                    visible: historyView.count === 0
                    text: qsTr("История пуста")
                    font.family: root.monoFont
                    font.pixelSize: 13
                    color: "#6f6654"
                }
            }
        }
    } // historyPanel

}
