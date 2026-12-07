// SPDX-License-Identifier: GPL-2.0-or-later
#include "DeckStyle.hpp"

namespace pld::style {

QString sheet(const QPalette& pal) {
    const QString accentHex = accent(pal).name();
    const QString surface = raisedSurface(pal);
    const QString border = subtleBorder(pal);
    const QString hover = isDark(pal) ? QStringLiteral("rgba(255,255,255,0.08)")
                                      : QStringLiteral("rgba(0,0,0,0.06)");
    const QString pressed = isDark(pal) ? QStringLiteral("rgba(255,255,255,0.14)")
                                        : QStringLiteral("rgba(0,0,0,0.10)");

    // Consistent neutral hover/press states; persistent state is shown by glyph color.
    // Keep keyboard navigation, but do not retain an accent outline after clicking.
    return QStringLiteral(R"(
#pldRoot QPushButton[pldIcon="true"] {
    border: 1px solid transparent;
    border-radius: %5px;
    background: transparent;
    padding: 0px;
}
#pldRoot QPushButton[pldIcon="true"]:hover { background: %3; }
#pldRoot QPushButton[pldIcon="true"]:pressed { background: %4; }
#pldRoot QPushButton[pldIcon="true"]:focus { border: 1px solid transparent; outline: none; }
#pldRoot QPushButton[pldIcon="true"]:disabled { color: palette(mid); }

#pldCard {
    background: %2;
    border: 1px solid %6;
    border-radius: %5px;
}

#pldSeek::groove:horizontal {
    height: 4px;
    border-radius: 2px;
    background: %6;
}
#pldSeek::sub-page:horizontal {
    height: 4px;
    border-radius: 2px;
    background: %1;
}
#pldSeek::handle:horizontal {
    width: 4px;
    height: 10px;
    margin: -4px 0;
    border-radius: 0px;
    background: transparent;
}
#pldSeek:focus { outline: none; }
#pldVolume::groove:horizontal {
    height: 2px;
    border-radius: 1px;
    background: rgba(0,0,0,0.45);
}
#pldVolume::sub-page:horizontal {
    height: 2px;
    border-radius: 1px;
    background: %1;
}
#pldVolume::handle:horizontal {
    width: 8px;
    height: 8px;
    margin: -3px 0;
    border-radius: 4px;
    background: #ededed;
}
#pldVolume:focus { outline: none; }

#pldRoot QLineEdit {
    border: 1px solid %6;
    border-radius: %5px;
    padding: 3px 6px;
}
#pldRoot QLineEdit:focus { border: 1px solid %6; outline: none; }
#pldRoot QLineEdit#pldSearchEdit:focus { border: 1px solid %6; outline: none; }

#pldRoot QComboBox {
    border: 1px solid %6;
    border-radius: %5px;
    padding: 2px 6px;
}
#pldRoot QComboBox:focus { border: 1px solid %6; outline: none; }

#pldRoot QComboBox#pldPlaylistPicker,
#pldRoot QComboBox#pldSourcePicker,
#pldRoot QLineEdit#pldSearchEdit {
    padding-top: 2px;
    padding-bottom: 2px;
    padding-left: 6px;
    padding-right: 6px;
}
#pldRoot QComboBox#pldPlaylistPicker::drop-down,
#pldRoot QComboBox#pldSourcePicker::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
}

#pldList {
    border: 1px solid %6;
    border-radius: %5px;
}
#pldList::item { padding: 3px 4px; border-radius: 3px; }
#pldList::item:hover { background: %3; }
#pldList:focus { border: 1px solid %6; outline: none; }
)")
        .arg(accentHex, surface, hover, pressed)
        .arg(kRadius)
        .arg(border);
}

} // namespace pld::style
