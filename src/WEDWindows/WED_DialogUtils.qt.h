#ifndef WED_DialogUtils_H
#define WED_DialogUtils_H

// What WED's own Qt dialogs share.

#include <QDialog>
#include <QPixmap>
#include <QPointer>
#include <functional>

// Shows the one dialog that `open` stands for, in front of the window that the user is in. If it is already open there, it only
// comes to the front. `make` gets the parent. The dialog is deleted when it closes, and with that window.
void		WED_ShowDialog(QPointer<QDialog>& open, const std::function<QDialog *(QWidget * parent)>& make);

QPixmap		WED_Logo(int height, qreal pixel_scale);		// the globe with the brush, height in logical pixels

#endif /* WED_DialogUtils_H */
