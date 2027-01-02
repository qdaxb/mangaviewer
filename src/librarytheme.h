#ifndef LIBRARYTHEME_H
#define LIBRARYTHEME_H

#include <QString>

namespace LibraryTheme {

inline const char *bg() { return "#12141a"; }
inline const char *surface() { return "#1c1f2a"; }
inline const char *card() { return "#242836"; }
inline const char *cardHover() { return "#2e3344"; }
inline const char *border() { return "#343a4a"; }
inline const char *text() { return "#f2f4f8"; }
inline const char *muted() { return "#9aa3b5"; }
inline const char *accent() { return "#6ea8fe"; }
inline const char *accentText() { return "#0b1220"; }
inline const char *badgeUnread() { return "#3d4454"; }
inline const char *badgeProgress() { return "#c9842a"; }
inline const char *badgeDone() { return "#2f9e6b"; }
inline const char *danger() { return "#d06767"; }

inline const char *radiusCard() { return "12px"; }
inline const char *radiusControl() { return "8px"; }
inline const char *spaceXs() { return "4px"; }
inline const char *spaceSm() { return "8px"; }
inline const char *spaceMd() { return "16px"; }
inline const char *spaceLg() { return "24px"; }

inline int coverW() { return 160; }
inline int coverH() { return 220; }
inline int cardW() { return 176; }
inline int cardH() { return 292; }
inline int recentH() { return 168; }
inline int toolbarH() { return 56; }
inline int chapterRowH() { return 44; }

inline const char *fontBody() { return "13px"; }
inline const char *fontTitle() { return "16px"; }
inline const char *fontWindow() { return "20px"; }

inline QString styleSheet()
{
    return QString::fromLatin1(
        "LibraryWindow {"
        "  background-color: %1;"
        "  color: %2;"
        "}"
        "QWidget {"
        "  background-color: %1;"
        "  color: %2;"
        "  font-size: %3;"
        "}"
        "QLabel {"
        "  background-color: transparent;"
        "  color: %2;"
        "}"
        "QLabel#windowTitleLabel {"
        "  font-size: %4;"
        "  font-weight: 600;"
        "  color: %2;"
        "}"
        "QLabel#sectionLabel {"
        "  font-size: %5;"
        "  font-weight: 600;"
        "  color: %2;"
        "}"
        "QLabel#mutedLabel {"
        "  color: %6;"
        "}"
        "QLabel#errorLabel {"
        "  color: %7;"
        "}"
        "QLabel#emptyLabel {"
        "  color: %6;"
        "  font-size: %5;"
        "}"
        "QFrame#toolbar,"
        "QFrame#seriesHeader {"
        "  background-color: %8;"
        "  border: none;"
        "  border-bottom: 1px solid %9;"
        "}"
        "QLineEdit#searchField {"
        "  background-color: %8;"
        "  color: %2;"
        "  border: 1px solid %9;"
        "  border-radius: %10;"
        "  padding: 6px 10px;"
        "  selection-background-color: %11;"
        "  selection-color: %12;"
        "}"
        "QLineEdit#searchField:focus {"
        "  border: 1px solid %11;"
        "}"
        "QPushButton {"
        "  background-color: %8;"
        "  color: %2;"
        "  border: 1px solid %9;"
        "  border-radius: %10;"
        "  padding: 6px 12px;"
        "  min-height: 28px;"
        "}"
        "QPushButton:hover {"
        "  background-color: %13;"
        "  border: 1px solid %11;"
        "}"
        "QPushButton:pressed {"
        "  background-color: %14;"
        "}"
        "QPushButton#accentButton {"
        "  background-color: %11;"
        "  color: %12;"
        "  border: 1px solid %11;"
        "  font-weight: 600;"
        "}"
        "QPushButton#accentButton:hover {"
        "  background-color: #8cbcff;"
        "  border: 1px solid #8cbcff;"
        "}"
        "QListView {"
        "  background-color: %1;"
        "  border: none;"
        "  outline: none;"
        "  color: %2;"
        "}"
        "QListView::item {"
        "  background-color: transparent;"
        "}"
        "QScrollBar:vertical {"
        "  background: %1;"
        "  width: 10px;"
        "  margin: 0;"
        "}"
        "QScrollBar::handle:vertical {"
        "  background: %9;"
        "  border-radius: 4px;"
        "  min-height: 24px;"
        "}"
        "QScrollBar::add-line:vertical,"
        "QScrollBar::sub-line:vertical {"
        "  height: 0;"
        "}"
        "QScrollBar:horizontal {"
        "  background: %1;"
        "  height: 10px;"
        "  margin: 0;"
        "}"
        "QScrollBar::handle:horizontal {"
        "  background: %9;"
        "  border-radius: 4px;"
        "  min-width: 24px;"
        "}"
        "QScrollBar::add-line:horizontal,"
        "QScrollBar::sub-line:horizontal {"
        "  width: 0;"
        "}"
        )
        .arg(QLatin1String(bg()))
        .arg(QLatin1String(text()))
        .arg(QLatin1String(fontBody()))
        .arg(QLatin1String(fontWindow()))
        .arg(QLatin1String(fontTitle()))
        .arg(QLatin1String(muted()))
        .arg(QLatin1String(danger()))
        .arg(QLatin1String(surface()))
        .arg(QLatin1String(border()))
        .arg(QLatin1String(radiusControl()))
        .arg(QLatin1String(accent()))
        .arg(QLatin1String(accentText()))
        .arg(QLatin1String(cardHover()))
        .arg(QLatin1String(card()));
}

} // namespace LibraryTheme

#endif // LIBRARYTHEME_H
