#include "WED_SignWidget.qt.h"
#include "GUI_Resources.h"
#include "WED_EnumSystem.h"

#include <QApplication>
#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmapCache>
#include <QRadioButton>
#include <QStyle>
#include <QStyleOptionFrame>
#include <iterator>

#define TILE		32				// height of a sign in taxi_sign.png
#define INNER_EDGE	4				// what a glyph has at a side for its border, which goes if the next one has the same color
#define SIDE_GAP	10				// between front and back
#define COLUMNS		18				// of the palette. All glyphs, sorted by color, fill its rows with that, see MakePalette
#define SPACE		4				// between the tiles of the palette, and round the sign in its field

/************************************************************************************************************
 * PICTURES
 ************************************************************************************************************/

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

static int	WidthOf(const vector<sign_token>& side)
{
	int width = 0;
	for (const sign_token& t : side) width += t.calc_width();
	return width;
}

static void	DrawSide(QPainter& painter, int x, const vector<sign_token>& side)
{
	static const QImage glyphs = LoadGlyphs();
	for (const sign_token& t : side)
	{
		if (const glyph_tex_info * at = lookup_glyph(t.glyph, t.color))
		{
			const int cut = t.has_left_border || t.color == sign_color_independent ? 0 : INNER_EDGE;
			painter.drawImage(x, 0, glyphs, at->x * TILE + cut, at->y * TILE, t.calc_width(), TILE);
		}
		x += t.calc_width();
	}
}

// Put together in the size of the glyphs, and then scaled all at once: each glyph for itself would leave seams between them. Null for an empty sign.
static QPixmap	MakePicture(const vector<sign_token>& front, const vector<sign_token>& back, int height, qreal scale)
{
	const int begin = WidthOf(front) + SIDE_GAP, width = back.empty() ? begin - SIDE_GAP : begin + WidthOf(back);
	// Whole logical pixels: a view gives a picture only such room, and would scale it once more to fit in there
	const QSize size(qRound(qRound(width * height / qreal(TILE)) * scale), qRound(height * scale));
	if (size.isEmpty()) return QPixmap();
	QImage whole(width, TILE, QImage::Format_ARGB32_Premultiplied);
	whole.fill(Qt::transparent);
	QPainter painter(&whole);
	DrawSide(painter, 0, front);
	DrawSide(painter, begin, back);
	painter.end();
	QPixmap picture = QPixmap::fromImage(whole.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
	picture.setDevicePixelRatio(scale);
	return picture;
}

QPixmap	WED_SignPicture(const string& code, int height, qreal scale)
{
	const QString key = QString("WED_SignPicture %1 %2 %3").arg(height).arg(scale).arg(QString::fromStdString(code));
	QPixmap picture;
	if (QPixmapCache::find(key, &picture)) return picture;
	sign_data sign;
	if (!sign.from_code(code)) return picture;
	picture = MakePicture(sign.front, sign.back, height, scale);
	if (!picture.isNull()) QPixmapCache::insert(key, picture);
	return picture;
}

// The color of pavement, in every theme: the lines are white, yellow and black, and one of them can't be seen on any background of a list
static const QColor	kPavement(112, 112, 112);

static QPixmap	OneLine(int line, int side)
{
	const QString key = QString("WED_LinePicture %1 %2").arg(line).arg(side);
	QPixmap picture;
	if (line < 0 || QPixmapCache::find(key, &picture)) return picture;
	GUI_Resource res = GUI_LoadResource((string(ENUM_Name(line)) + ".png").c_str());
	if (!res) return picture;
	QImage dots;
	dots.loadFromData(reinterpret_cast<const uchar *>(GUI_GetResourceBegin(res)), int(GUI_GetResourceEnd(res) - GUI_GetResourceBegin(res)));
	GUI_UnloadResource(res);
	if (dots.isNull()) return picture;
	// They have 19 x 19 pixels. First each one gets some whole ones, else the edges of the lines are blurred.
	const int times = (side + dots.width() - 1) / dots.width();
	dots = dots.scaled(dots.size() * times).scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
	picture = QPixmap(side, side);
	picture.fill(kPavement);
	QPainter(&picture).drawImage((side - dots.width()) / 2, (side - dots.height()) / 2, dots);
	QPixmapCache::insert(key, picture);
	return picture;
}

QPixmap	WED_LinePicture(const set<int>& lines, int height, qreal scale)
{
	vector<QPixmap> each;
	const int side = qRound(height * scale), step = side + side / 6;
	for (int line : lines)
	{
		if (line == 0) continue;								// some sides have none
		each.push_back(OneLine(line, side));
		if (each.back().isNull()) return QPixmap();
	}
	if (each.empty()) return QPixmap();
	QPixmap all(step * (int(each.size()) - 1) + side, side);
	all.fill(Qt::transparent);
	QPainter painter(&all);
	for (size_t n = 0; n < each.size(); ++n) painter.drawPixmap(step * int(n), 0, each[n]);
	painter.end();
	all.setDevicePixelRatio(scale);
	return all;
}

/************************************************************************************************************
 * KEYS
 ************************************************************************************************************/

static const struct { parser_color_t color; Qt::Key key; const char * name; } kColors[] = {
	{ sign_color_yellow,	Qt::Key_Y, "Yellow" },
	{ sign_color_red,		Qt::Key_R, "Red" },
	{ sign_color_location,	Qt::Key_L, "Location" },
	{ sign_color_black,		Qt::Key_B, "Black" },
};

static const char * const	kWords[] = {						// for a screen reader: what isn't a letter or a digit
	"hyphen", "dot", "period", "slash", "space", "separator", "comma",
	"arrow up", "arrow down", "arrow left", "arrow right", "arrow up left", "arrow up right", "arrow down left", "arrow down right",
	"ILS critical area", "hazard", "no entry", "safety area", "Roman 1", "Roman 2", "Roman 3" };
static_assert(std::size(kWords) == glyph_r3 - glyph_dash + 1);

static parser_glyph_t	GlyphFor(QChar letter)
{
	const char c = letter.toUpper().toLatin1();				// 0 for what isn't in there
	return c == ' ' ? glyph_space : c == ',' ? glyph_comma : glyph_for_short_name(string(1, c));
}

static parser_glyph_t	GlyphFor(const QKeyEvent * e, Qt::KeyboardModifiers with)
{
	const bool alt = with == Qt::AltModifier, number = !with && e->modifiers() & Qt::KeypadModifier;
	switch (e->key()) {
	case Qt::Key_Left:	if (alt) return glyph_left;			break;
	case Qt::Key_Right:	if (alt) return glyph_right;		break;
	case Qt::Key_Up:	if (alt) return glyph_up;			break;
	case Qt::Key_Down:	if (alt) return glyph_down;			break;
	case Qt::Key_1:		if (number) return glyph_leftdown;	break;
	case Qt::Key_2:		if (number) return glyph_down;		break;
	case Qt::Key_3:		if (number) return glyph_rightdown;	break;
	case Qt::Key_4:		if (number) return glyph_left;		break;
	case Qt::Key_6:		if (number) return glyph_right;		break;
	case Qt::Key_7:		if (number) return glyph_leftup;	break;
	case Qt::Key_8:		if (number) return glyph_up;		break;
	case Qt::Key_9:		if (number) return glyph_rightup;	break;
	default:			break;
	}
	// Some keyboards need AltGr for "|" or "/", which is Ctrl and Alt on Windows, and Option on the Mac
	if (with && with != (APL ? Qt::KeyboardModifiers(Qt::AltModifier) : Qt::ControlModifier | Qt::AltModifier)) return glyph_Invalid;
	return e->text().size() == 1 ? GlyphFor(e->text().at(0)) : glyph_Invalid;
}

static bool	Is(const QKeyEvent * e, QKeySequence::StandardKey a, QKeySequence::StandardKey b)	{ return e->matches(a) || e->matches(b); }

// What a key does to a sign. False if it isn't one for signs.
static bool	PressKey(const QKeyEvent * e, sign_edit& edit)
{
	const Qt::KeyboardModifiers with = e->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
	const bool shift = e->modifiers() & Qt::ShiftModifier;
	const int count = int((edit.side ? edit.data.back : edit.data.front).size()), key = e->key();
	if (with == Qt::AltModifier && !shift)						// with Shift it can be a sign: "|" on a French Mac
		for (auto& c : kColors)
			if (key == c.key)									// not the text, as Option changes that on the Mac
			{
				edit.color = c.color;
				return true;
			}
	// On the Mac Home and End are for documents, and Cmd or Ctrl with an arrow for lines. Here both do.
	const bool all = e->matches(QKeySequence::SelectAll);
	const bool begin = Is(e, QKeySequence::MoveToStartOfLine, QKeySequence::SelectStartOfLine) || (!with && key == Qt::Key_Home);
	if (all || begin || Is(e, QKeySequence::MoveToEndOfLine, QKeySequence::SelectEndOfLine) || (!with && key == Qt::Key_End))
	{
		edit.end = begin ? 0 : count;
		if (all)			edit.start = 0;
		else if (!shift)	edit.start = edit.end;
		edit.Moved();
		return true;
	}
	if (!with) switch (key) {
	case Qt::Key_Backspace:
	case Qt::Key_Delete:
		if (edit.start == edit.end && key == Qt::Key_Backspace && edit.start > 0)	--edit.start;
		if (edit.start == edit.end && key == Qt::Key_Delete && edit.end < count)	++edit.end;
		edit.Erase();
		return true;
	case Qt::Key_Left:
	case Qt::Key_Right:
		edit.end += key == Qt::Key_Left ? -1 : 1;
		if (!shift) edit.start = edit.end;
		edit.Moved();
		return true;
	case Qt::Key_Up:
	case Qt::Key_Down:
		if (edit.side == (key == Qt::Key_Down)) return true;
		edit.side = !edit.side;
		edit.Moved();
		return true;
	default:
		break;
	}
	const parser_glyph_t glyph = GlyphFor(e, with);
	if (glyph == glyph_Invalid) return false;
	if (parser_is_color_legal(glyph, edit.color)) edit.Insert(glyph, edit.color);
	return true;
}

/************************************************************************************************************
 * ONE SIDE OF THE SIGN
 ************************************************************************************************************/

// Looks like a field for text of the style, and scrolls as one
class WED_SignWidget::Side : public QWidget {
public:
	Side(WED_SignWidget * sign, int side) : QWidget(sign), mSign(sign), mSide(side)
	{
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		setCursor(Qt::IBeamCursor);
	}
	QSize	sizeHint(void) const override
	{
		const QStyleOptionFrame frame = Frame();
		return style()->sizeFromContents(QStyle::CT_LineEdit, &frame, QSize(10 * Height(), Height()) + QSize(2 * SPACE, 2 * SPACE), this);
	}

protected:
	void	paintEvent(QPaintEvent *) override
	{
		const sign_edit& edit = mSign->mEdit;
		const bool active = edit.side == mSide;
		const QStyleOptionFrame frame = Frame();
		const QRect room = Room();
		const vector<sign_token>& tokens = Tokens();
		if (active) mScroll = qBound(X(edit.end) - room.width(), mScroll, X(edit.end));
		mScroll = qBound(0, mScroll, max(0, X(int(tokens.size())) - room.width()));

		QPainter painter(this);
		style()->drawPrimitive(QStyle::PE_PanelLineEdit, &frame, &painter, this);
		painter.setClipRect(room.adjusted(-SPACE, 0, SPACE, 0));
		painter.translate(room.left() - mScroll, room.top());
		const int above = (room.height() - Height()) / 2;
		painter.drawPixmap(0, above, MakePicture(tokens, {}, Height(), devicePixelRatioF()));
		if (!active) return;
		if (edit.start != edit.end)
		{
			QColor marked = palette().color(QPalette::Highlight);
			marked.setAlpha(150);
			painter.fillRect(QRect(QPoint(X(min(edit.start, edit.end)), 0), QPoint(X(max(edit.start, edit.end)) - 1, room.height() - 1)), marked);
		}
		if (!mSign->mCaret) return;
		const int width = style()->pixelMetric(QStyle::PM_TextCursorWidth, &frame, this);
		painter.fillRect(X(edit.end) - width, 0, 3 * width, room.height(), palette().base());		// else it can't be seen on a glyph of its color
		painter.fillRect(X(edit.end), 0, width, room.height(), palette().text());
	}
	void	mousePressEvent(QMouseEvent * e) override
	{
		if (e->button() == Qt::LeftButton) MoveTo(e, e->modifiers() & Qt::ShiftModifier && mSign->mEdit.side == mSide);
	}
	void	mouseMoveEvent(QMouseEvent * e) override
	{
		if (e->buttons() & Qt::LeftButton && mSign->mEdit.side == mSide) MoveTo(e, true);		// the release can be lost
	}

private:
	void	MoveTo(const QMouseEvent * e, bool select)
	{
		sign_edit& edit = mSign->mEdit;
		edit.side = mSide;
		edit.end = edit.data.insert_point(mSide, (int(e->position().x()) - Room().left() + mScroll) * TILE / Height());
		if (!select) edit.start = edit.end;
		edit.Moved();
		mSign->Refresh();
	}
	const vector<sign_token>&	Tokens(void) const	{ return mSide ? mSign->mEdit.data.back : mSign->mEdit.data.front; }
	int		Height(void) const		{ return max(TILE, fontMetrics().height() * 3 / 2); }			// of the sign
	int		X(int token) const		{ return qRound(mSign->mEdit.data.left_offset(mSide, token) * Height() / qreal(TILE)); }	// where it begins

	QStyleOptionFrame	Frame(void) const
	{
		QStyleOptionFrame frame;
		frame.initFrom(this);
		frame.lineWidth = style()->pixelMetric(QStyle::PM_DefaultFrameWidth, &frame, this);
		frame.state |= QStyle::State_Sunken;
		frame.state.setFlag(QStyle::State_HasFocus, mSign->hasFocus() && mSign->mEdit.side == mSide);
		return frame;
	}
	QRect	Room(void) const
	{
		const QStyleOptionFrame frame = Frame();
		return style()->subElementRect(QStyle::SE_LineEditContents, &frame, this).adjusted(SPACE, 0, -SPACE, 0);
	}

	WED_SignWidget *	mSign;
	const int			mSide;
	int					mScroll = 0;
};

/************************************************************************************************************
 * EDITOR
 ************************************************************************************************************/

static QIcon	GlyphIcon(parser_glyph_t glyph, parser_color_t color, const QWidget * on, int height)
{
	const int border = color != sign_color_independent;
	return MakePicture({ { glyph, color, border, border } }, {}, height, on->devicePixelRatioF());
}

WED_SignWidget::WED_SignWidget(QWidget * parent) : QWidget(parent)
{
	setFocusPolicy(Qt::StrongFocus);
	setAccessibleName("Taxi sign");
	setAttribute(Qt::WA_NoMousePropagation);					// a click between the parts is none for what is behind
	QGridLayout * all = new QGridLayout(this);
	for (int side = 0; side < 2; ++side)
	{
		all->addWidget(new QLabel(side ? "Back" : "Front"), side, 0);
		all->addWidget(mSides[side] = new Side(this, side), side, 1);
	}
	all->addWidget(new QLabel("Color"), 2, 0);
	all->addWidget(MakeColors(), 2, 1, Qt::AlignLeft);
	all->addWidget(MakePalette(), 3, 0, 1, 2, Qt::AlignCenter);
	Refresh();
}

QWidget *	WED_SignWidget::MakeColors(void)
{
	QWidget * all = new QWidget;
	QHBoxLayout * row = new QHBoxLayout(all);
	row->setContentsMargins(0, 0, 0, 0);
	mColors = new QButtonGroup(this);
	for (auto& c : kColors)
	{
		QRadioButton * button = new QRadioButton(c.name);
		button->setIcon(GlyphIcon(glyph_1, c.color, this, fontMetrics().height()));
		button->setIconSize(QSize(fontMetrics().height(), fontMetrics().height()));
		button->setToolTip(QKeySequence(Qt::ALT | c.key).toString(QKeySequence::NativeText));
		button->setFocusPolicy(Qt::NoFocus);
		mColors->addButton(button, c.color);
		row->addWidget(button);
	}
	connect(mColors, &QButtonGroup::idClicked, this, [this](int color)
	{
		mEdit.color = parser_color_t(color);
		Refresh();
	});
	return all;
}

class Palette : public QListWidget {
protected:
	void	mouseDoubleClickEvent(QMouseEvent * e) override		{ mousePressEvent(e); }		// two quick clicks are two. Qt has a signal for the second one, but at any button.
};

// The glyphs come as letters, digits, signs and arrows. So yellow and red have three full rows each and location two. The last row has the separator of that,
// the black digits, and what has no color.
QWidget *	WED_SignWidget::MakePalette(void)
{
	const int height = fontMetrics().height() + SPACE, cell = height + SPACE;
	Palette * list = new Palette;
	list->setViewMode(QListView::IconMode);
	list->setMovement(QListView::Static);
	list->setSelectionMode(QAbstractItemView::NoSelection);
	list->setFocusPolicy(Qt::NoFocus);
	list->setFrameShape(QFrame::NoFrame);
	list->viewport()->setAutoFillBackground(false);				// these are buttons, not a list
	list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	list->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
	list->setIconSize(QSize(2 * height, height));
	int cells = 0;
	for (parser_color_t color : { sign_color_yellow, sign_color_red, sign_color_location, sign_color_black, sign_color_independent })
		for (int g = glyph_A; g <= glyph_r3; ++g)
		{
			const parser_glyph_t glyph = parser_glyph_t(g);
			if (!parser_is_color_legal(glyph, color)) continue;
			QListWidgetItem * item = new QListWidgetItem(GlyphIcon(glyph, color, this, height), QString(), list);
			const int wide = lookup_glyph(glyph, color)->width;
			item->setSizeHint(QSize(wide * cell, cell));
			const QString name = QString::fromStdString(parser_name_for_glyph(glyph));
			item->setToolTip(name);
			const QString spoken = g < glyph_dash ? name : QString(kWords[g - glyph_dash]);
			item->setData(Qt::AccessibleTextRole, spoken);
			for (auto& c : kColors) if (c.color == color) item->setData(Qt::AccessibleTextRole, QString("%1 %2").arg(c.name, spoken));
			item->setData(Qt::UserRole, g);
			item->setData(Qt::UserRole + 1, int(color));
			cells += wide;
		}
	list->setFixedSize(COLUMNS * cell + 1, (cells + COLUMNS - 1) / COLUMNS * cell);		// Qt begins a new row one pixel early
	connect(list, &QListWidget::itemClicked, this, [this](const QListWidgetItem * item)
	{
		const parser_color_t color = parser_color_t(item->data(Qt::UserRole + 1).toInt());
		if (color != sign_color_independent) mEdit.color = color;
		mEdit.Insert(parser_glyph_t(item->data(Qt::UserRole).toInt()), color);
		Refresh();
	});
	return list;
}

bool	WED_SignWidget::SetCode(const string& code)
{
	sign_edit edit;
	if (!edit.data.from_code(code)) return false;
	edit.start = edit.end = int(edit.data.front.size());
	edit.Moved();
	mEdit = edit;
	mSet = code;
	mRead = edit.data.to_code();
	Refresh();
	return true;
}

bool	WED_SignWidget::IsChanged(void) const	{ return mEdit.data.to_code() != mRead; }

string	WED_SignWidget::GetCode(void) const		{ return IsChanged() ? mEdit.data.to_code() : mSet; }

void	WED_SignWidget::Refresh(void)
{
	mCaret = hasFocus();
	const int flash = QApplication::cursorFlashTime() / 2;		// 0 if the user wants none
	if (mCaret && flash > 0)	mBlink.start(flash, this);
	else						mBlink.stop();
	mColors->button(mEdit.color)->setChecked(true);
	setAccessibleDescription(QString::fromStdString(GetCode()));
	for (Side * side : mSides) side->update();
}

bool	WED_SignWidget::event(QEvent * e)
{
	if (e->type() == QEvent::ShortcutOverride)					// else a menu opens at Alt+R
	{
		sign_edit unused = mEdit;
		if (PressKey(static_cast<QKeyEvent *>(e), unused))
		{
			e->accept();
			return true;
		}
	}
	return QWidget::event(e);
}

void	WED_SignWidget::keyPressEvent(QKeyEvent * e)
{
	if (PressKey(e, mEdit))	Refresh();
	else					QWidget::keyPressEvent(e);
}

void	WED_SignWidget::inputMethodEvent(QInputMethodEvent * e)
{
	for (QChar letter : e->commitString())
	{
		const parser_glyph_t glyph = GlyphFor(letter);
		if (parser_is_color_legal(glyph, mEdit.color)) mEdit.Insert(glyph, mEdit.color);
	}
	Refresh();
}

void	WED_SignWidget::focusInEvent(QFocusEvent * e)
{
	QWidget::focusInEvent(e);
	Refresh();
}

void	WED_SignWidget::focusOutEvent(QFocusEvent * e)
{
	QWidget::focusOutEvent(e);
	Refresh();
}

void	WED_SignWidget::timerEvent(QTimerEvent *)
{
	mCaret = !mCaret;
	mSides[mEdit.side]->update();
}
