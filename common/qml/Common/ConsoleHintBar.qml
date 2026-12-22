import QtQuick
import Konsolos.Common

// The console's bottom hint bar: retroBar background, no separator.
HintBar {
    barColor: Theme.retroBar
    barHeight: Theme.retroHintBarHeight
    showDivider: false
    sideMargin: 14
}
