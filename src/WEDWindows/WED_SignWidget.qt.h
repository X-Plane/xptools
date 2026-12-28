#ifndef WED_SignWidget_H
#define WED_SignWidget_H

#include <QPixmap>
#include <string>

QPixmap		WED_SignPicture(const std::string& code, int height, qreal scale);	// front, and after a gap the back. Null if the code can't be read, or there is nothing on the sign

#endif /* WED_SignWidget_H */
