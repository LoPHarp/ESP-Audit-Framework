import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1000
    height: 650
    visible: true
    title: "ESP Audit Framework — Controller"

    property var selectedAp: null

    header: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.margins: 6
            spacing: 8

            ComboBox {
                id: portsCombo
                model: serialLink.availablePorts
                Layout.preferredWidth: 160
            }
            Button {
                text: "Обновить порты"
                onClicked: serialLink.refreshPorts()
            }
            Button {
                text: serialLink.connected ? "Отключиться" : "Подключиться"
                onClicked: serialLink.connected
                           ? serialLink.disconnectPort()
                           : serialLink.connectToPort(portsCombo.currentText)
            }
            Label {
                text: serialLink.connected ? "● соединено" : "○ нет соединения"
                color: serialLink.connected ? "#2e7d32" : "#b71c1c"
            }
            Item { Layout.fillWidth: true }
            CheckBox {
                text: "Пассивный сбор EAPOL"
                onToggled: serialLink.setPassiveEapol(checked)
            }
            Button {
                text: "Скан: старт"
                onClicked: serialLink.startScan()
            }
            Button {
                text: "Скан: стоп"
                onClicked: serialLink.stopScan()
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 8

        // --- Левая колонка: точки доступа ---
        ColumnLayout {
            Layout.preferredWidth: 420
            Layout.fillHeight: true
            spacing: 4

            Label { text: "Точки доступа (" + serialLink.accessPoints.length + ")"; font.bold: true }

            ListView {
                id: apList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: serialLink.accessPoints
                delegate: ItemDelegate {
                    width: apList.width
                    highlighted: window.selectedAp && window.selectedAp.bssid === modelData.bssid
                    onClicked: window.selectedAp = modelData

                    contentItem: ColumnLayout {
                        spacing: 2
                        RowLayout {
                            Label { text: modelData.ssid.length > 0 ? modelData.ssid : "<скрыта>"; font.bold: true }
                            Item { Layout.fillWidth: true }
                            Label { text: modelData.rssi + " dBm" }
                        }
                        Label {
                            font.pixelSize: 11
                            opacity: 0.7
                            text: modelData.bssid + "  ·  канал " + modelData.channel
                                  + "  ·  клиентов: " + modelData.clients
                                  + (modelData.wpa3 ? "  ·  WPA3" : "")
                                  + "  ·  PMF: " + modelData.pmf
                        }
                    }
                }
            }
        }

        // --- Правая колонка: действия и телеметрия ---
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 10

            Label {
                font.bold: true
                text: window.selectedAp
                      ? ("Цель: " + (window.selectedAp.ssid.length > 0 ? window.selectedAp.ssid : "<скрыта>")
                         + "  (" + window.selectedAp.bssid + ", канал " + window.selectedAp.channel + ")")
                      : "Цель не выбрана — выберите точку доступа слева"
            }

            GridLayout {
                columns: 2
                columnSpacing: 8
                rowSpacing: 8
                enabled: window.selectedAp !== null

                Button {
                    text: "Deauth: broadcast (все клиенты)"
                    Layout.fillWidth: true
                    onClicked: serialLink.startDeauth("broadcast_ap", window.selectedAp.bssid, "", window.selectedAp.channel)
                }
                Button {
                    text: "Deauth: спам по AP"
                    Layout.fillWidth: true
                    onClicked: serialLink.startDeauth("spam_ap", window.selectedAp.bssid, "", window.selectedAp.channel)
                }
                Button {
                    text: "Beacon Spam (канал цели)"
                    Layout.fillWidth: true
                    onClicked: serialLink.startBeaconSpam(window.selectedAp.channel)
                }
                Button {
                    text: "PMKID атака"
                    Layout.fillWidth: true
                    onClicked: serialLink.startPmkid(window.selectedAp.bssid, window.selectedAp.ssid, window.selectedAp.channel)
                }
            }

            RowLayout {
                spacing: 8
                Button {
                    text: "Глобальный спам (Deauth, все AP)"
                    onClicked: serialLink.startDeauth("global", "", "", 1)
                }
                Button {
                    text: "Beacon Spam (все каналы)"
                    onClicked: serialLink.startBeaconSpam(0)
                }
                Button {
                    text: "Стоп все атаки"
                    highlighted: true
                    onClicked: serialLink.stopAllAttacks()
                }
            }

            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    Label { text: "Телеметрия"; font.bold: true }
                    Label { text: "Атака: " + (serialLink.telemetry.attack || "none") }
                    Label {
                        visible: serialLink.telemetry.attack !== undefined && serialLink.telemetry.attack !== "none"
                        text: "Пакетов отправлено: " + (serialLink.telemetry.packets_sent || 0)
                              + "   EAPOL: " + (serialLink.telemetry.eapol_count || 0)
                    }
                    Label {
                        visible: serialLink.telemetry.attack === "pmkid"
                        text: "PMKID захвачен: " + (serialLink.telemetry.caught ? "да" : "нет")
                    }
                    Label { text: "Сессия EAPOL (всего): " + (serialLink.telemetry.session_eapol || 0) }
                    Item { Layout.fillHeight: true }
                }
            }
        }
    }

    footer: ToolBar {
        visible: serialLink.lastError.length > 0
        Label {
            anchors.fill: parent
            anchors.margins: 6
            color: "#b71c1c"
            text: serialLink.lastError
        }
    }
}
