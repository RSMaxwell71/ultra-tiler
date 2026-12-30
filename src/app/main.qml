// ultra-tiler settings window. Every control edits the
// staged copy in `settings` (SettingsModel): settings are written only by Apply. The profile bar's
// Save as, Rename and Delete act on profile files at once.
import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
    id: root
    // kwinrc or the profiles may have changed while the window was in the background
    onActiveChanged: if (active) settings.reload()
    title: "ultra-tiler settings"
    width: Kirigami.Units.gridUnit * 46
    height: Kirigami.Units.gridUnit * 34
    minimumWidth: Kirigami.Units.gridUnit * 34
    minimumHeight: Kirigami.Units.gridUnit * 24

    readonly property var layouts: ["Dwindle", "Master-stack", "Monocle", "Quarter", "Rows"]
    readonly property var sections: [
        { title: "Layouts", icon: "view-grid" },
        { title: "Gaps and sizes", icon: "transform-scale" },
        { title: "Window lists", icon: "view-list-details" },
        { title: "Appearance", icon: "preferences-desktop-color" }
    ]
    property bool closeAnyway: false

    onClosing: close => {
        if (settings.dirty && !closeAnyway) {
            close.accepted = false
            closePrompt.open()
        }
    }

    // ---- one control per kind of setting; `key` is the kcfg entry name ----
    component IntSetting: QQC2.SpinBox {
        required property string key
        Kirigami.FormData.label: settings.labels[key] + ":"
        editable: true
        value: settings.staged[key]
        onValueModified: settings.set(key, value)
    }
    component BoolSetting: QQC2.CheckBox {
        required property string key
        text: settings.labels[key]
        checked: settings.staged[key]
        onToggled: settings.set(key, checked)
    }
    component TextSetting: QQC2.TextField {
        required property string key
        Kirigami.FormData.label: settings.labels[key] + ":"
        Layout.fillWidth: true
        text: settings.staged[key]
        onTextEdited: settings.set(key, text)
    }
    component LayoutSetting: QQC2.ComboBox {
        required property string key
        Kirigami.FormData.label: settings.labels[key] + ":"
        model: root.layouts
        currentIndex: settings.staged[key]
        onActivated: index => settings.set(key, index)
    }

    pageStack.initialPage: Kirigami.Page {
        padding: 0
        titleDelegate: Kirigami.Heading {
            level: 2
            text: root.sections[rail.currentIndex].title
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: settings.modifiedKeys.length > 0
                type: Kirigami.MessageType.Warning
                text: "The live settings differ from profile \"" + settings.activeProfile + "\": "
                      + settings.modifiedKeys.join(", ")
            }
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: settings.invalidKeys.length > 0
                type: Kirigami.MessageType.Information
                text: "These stored values are invalid, so the tiler uses their defaults: "
                      + settings.invalidKeys.join(", ") + ". Apply writes the values shown here."
            }
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: settings.error !== ""
                type: Kirigami.MessageType.Error
                text: settings.error
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // section rail
                ListView {
                    id: rail
                    Layout.fillHeight: true
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 11
                    model: root.sections
                    delegate: QQC2.ItemDelegate {
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        icon.name: modelData.icon
                        text: modelData.title
                        highlighted: ListView.isCurrentItem
                        onClicked: rail.currentIndex = index
                    }
                }
                Kirigami.Separator { Layout.fillHeight: true }

                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.margins: Kirigami.Units.largeSpacing
                    currentIndex: rail.currentIndex

                    Kirigami.FormLayout {
                        LayoutSetting { key: "landscapeLayout" }
                        LayoutSetting { key: "portraitLayout" }
                        TextSetting { key: "screenOverrides"; placeholderText: "e.g. DP-2:monocle, HDMI-A-1:dwindle" }
                        TextSetting { key: "loneOverrides"; placeholderText: "e.g. portrait:half-height, DP-1:half-width" }
                        QQC2.SpinBox {
                            // stored as a ratio, edited as a percentage
                            Kirigami.FormData.label: settings.labels["masterRatio"] + ":"
                            from: 10; to: 90; stepSize: 5; editable: true
                            value: Math.round(settings.staged["masterRatio"] * 100)
                            textFromValue: v => v + " %"
                            valueFromText: t => parseInt(t)
                            // the style's default validator refuses "55 %", so typing did nothing
                            validator: RegularExpressionValidator { regularExpression: /[0-9]{0,2} ?%?/ }
                            onValueModified: settings.set("masterRatio", value / 100)
                        }
                        IntSetting { key: "masterCount"; from: 1; to: 10 }
                    }

                    Kirigami.FormLayout {
                        IntSetting { key: "gapInner"; from: 0; to: 200 }
                        IntSetting { key: "gapOuter"; from: 0; to: 200 }
                        BoolSetting { key: "smartGaps" }
                        BoolSetting { key: "borderless" }
                    }

                    Kirigami.FormLayout {
                        TextSetting { key: "floatList"; placeholderText: "class or title, comma separated, e.g. kcalc" }
                        TextSetting { key: "centerList"; placeholderText: "e.g. All shortcuts" }
                        TextSetting { key: "ignoreList"; placeholderText: "e.g. steam_app_*" }
                        TextSetting { key: "opaqueList"; placeholderText: "e.g. firefox, steam_app_*" }
                        QQC2.Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: "Entries match a window class (also its last part, so kcalc matches org.kde.kcalc) or part of a title. An entry ending in * matches every class that starts with it."
                            opacity: 0.7
                        }
                    }

                    Kirigami.FormLayout {
                        IntSetting { key: "cornerRadius"; from: 0; to: 64 }
                        IntSetting { key: "borderWidth"; from: 0; to: 20 }
                        BoolSetting { key: "borderAccent" }
                        RowLayout {
                            Kirigami.FormData.label: settings.labels["borderColor"] + ":"
                            enabled: !settings.staged["borderAccent"]
                            TextSetting { key: "borderColor"; Layout.preferredWidth: Kirigami.Units.gridUnit * 8 }
                            Rectangle {
                                width: Kirigami.Units.gridUnit * 1.5; height: width; radius: 4
                                color: String(settings.staged["borderColor"]).startsWith("#")
                                       ? settings.staged["borderColor"] : "rgb(" + settings.staged["borderColor"] + ")"
                                border.color: Kirigami.Theme.textColor
                            }
                        }
                        IntSetting { key: "glowSize"; from: 0; to: 64 }
                        IntSetting { key: "glowStrength"; from: 0; to: 100 }
                        IntSetting { key: "shadowSize"; from: 0; to: 128 }
                        IntSetting { key: "shadowStrength"; from: 0; to: 100 }
                        IntSetting { key: "opacity"; from: 10; to: 100 }
                    }
                }
            }
        }

        // ---- profile bar ----
        footer: QQC2.ToolBar {
            RowLayout {
                anchors.fill: parent
                QQC2.Label { text: "Profile:" }
                QQC2.ComboBox {
                    id: profilePicker
                    model: settings.profiles
                    currentIndex: settings.profiles.indexOf(settings.pendingProfile)
                    onActivated: index => settings.selectProfile(settings.profiles[index])
                    Layout.preferredWidth: Kirigami.Units.gridUnit * 9
                }
                QQC2.ToolButton { icon.name: "document-save-as"; text: "Save as…"; onClicked: nameDialog.ask("save") }
                QQC2.ToolButton {
                    icon.name: "edit-rename"; text: "Rename…"
                    enabled: settings.pendingProfile !== ""
                    onClicked: nameDialog.ask("rename")
                }
                QQC2.ToolButton {
                    icon.name: "edit-delete"; text: "Delete"
                    enabled: settings.pendingProfile !== ""
                    onClicked: settings.deleteProfile(settings.pendingProfile)
                }
                QQC2.ToolButton {
                    icon.name: "edit-undo"; text: "Revert"
                    enabled: settings.pendingProfile !== ""
                    onClicked: settings.revert()
                }
                Item { Layout.fillWidth: true }
                QQC2.Button { icon.name: "edit-clear"; text: "Discard"; enabled: settings.dirty; onClicked: settings.discard() }
                QQC2.Button { icon.name: "dialog-ok-apply"; text: "Apply"; enabled: settings.dirty; highlighted: true; onClicked: settings.apply() }
            }
        }
    }

    Kirigami.PromptDialog {
        id: nameDialog
        property string mode: "save"
        function ask(m) {
            mode = m
            nameField.text = m === "rename" ? settings.pendingProfile : ""
            open()
            nameField.forceActiveFocus()
        }
        title: mode === "save" ? "Save as a new profile" : "Rename profile"
        standardButtons: Kirigami.Dialog.Ok | Kirigami.Dialog.Cancel
        QQC2.TextField {
            id: nameField
            placeholderText: "1 to 64 letters, digits, spaces, - or _ (no space at either end)"
            onAccepted: nameDialog.accept()
        }
        onAccepted: mode === "save" ? settings.saveAs(nameField.text) : settings.renameProfile(settings.pendingProfile, nameField.text)
    }

    Kirigami.PromptDialog {
        id: closePrompt
        title: "Apply the changes?"
        subtitle: "Some settings are changed but not applied."
        standardButtons: Kirigami.Dialog.Cancel
        customFooterActions: [
            Kirigami.Action {
                text: "Apply"; icon.name: "dialog-ok-apply"
                onTriggered: { if (settings.apply()) { root.closeAnyway = true; root.close() } }
            },
            Kirigami.Action {
                text: "Discard"; icon.name: "edit-clear"
                onTriggered: { settings.discard(); root.closeAnyway = true; root.close() }
            }
        ]
    }
}
