#include "WED_SignWidget.qt.h"
#include "GUI_Resources.h"
#include "WED_SignModel.h"

#include <QImage>
#include <QPainter>
#include <QPixmapCache>

#define TILE		32				// height of a sign in taxi_sign.png
#define INNER_EDGE	4				// what a glyph has at a side for its border, which goes if the next one has the same color
#define SIDE_GAP	10				// between front and back

static QImage	LoadGlyphs(void)
{
	QImage all;
	if (GUI_Resource res = GUI_LoadResource("taxi_sign.png"))
	{
		all.loadFromData(reinterpret_cast<const uchar *>(GUI_GetResourceBegin(res)), int(GUI_GetResourceEnd(res) - GUI_GetResourceBegin(res)));
		GUI_UnloadResource(res);
	}
	return all;
}

QPixmap	WED_SignPicture(const string& code, int height, qreal scale)
{
	const QString key = QString("WED_SignPicture %1 %2 %3").arg(height).arg(scale).arg(QString::fromStdString(code));
	QPixmap picture;
	if (QPixmapCache::find(key, &picture)) return picture;
	static const QImage glyphs = LoadGlyphs();
	sign_data sign;
	if (glyphs.isNull() || !sign.from_code(code)) return picture;
	const int front = sign.calc_width(0), back = sign.calc_width(1);
	const int width = front + (back ? SIDE_GAP + back : 0);
	// Whole logical pixels: a view gives a picture only such room, and would scale it once more to fit in there
	const QSize size(qRound(qRound(width * height / qreal(TILE)) * scale), qRound(height * scale));
	if (size.isEmpty()) return picture;

	// First in the size of the glyphs, then all of it at once: each one for itself would leave seams between them
	QImage whole(width, TILE, QImage::Format_ARGB32_Premultiplied);
	whole.fill(Qt::transparent);
	QPainter painter(&whole);
	for (int side = 0; side < 2; ++side)
	{
		int x = side ? front + SIDE_GAP : 0;
		for (const sign_token& t : side ? sign.back : sign.front)
		{
			if (const glyph_tex_info * at = lookup_glyph(t.glyph, t.color))
			{
				const int cut = t.has_left_border || t.color == sign_color_independent ? 0 : INNER_EDGE;
				painter.drawImage(x, 0, glyphs, at->x * TILE + cut, at->y * TILE, t.calc_width(), TILE);
			}
			x += t.calc_width();
		}
	}
	painter.end();
	picture = QPixmap::fromImage(whole.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
	picture.setDevicePixelRatio(scale);
	QPixmapCache::insert(key, picture);
	return picture;
}
