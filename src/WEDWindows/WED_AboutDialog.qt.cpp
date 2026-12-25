#include "WED_AboutDialog.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Version.h"

#include <QKeyEvent>
#include <QLabel>
#include <QVBoxLayout>
#include <QtCore/qtcoreversion.h>

static const char * kText =
	"<h2>WorldEditor " WED_VERSION_STRING "</h2>"
	"<p>" WED_COPYRIGHT_STRING "<br>"
	"Compiled on " __DATE__ " " __TIME__
#if GATEWAY_IMPORT_MODE
	" - GATEWAY IMPORT MODE enabled"
#endif
	"</p>"
	"<p>This software is <a href=\"http://developer.x-plane.com/code\">available under an open license</a>, for more info see<br>"
	"developer.x-plane.com/code</p>"			// on a line of its own, or it breaks at the hyphen
	"<p>OSM data available under CC-BY-SA 2.0 license from the OpenStreetMap foundation, "
	"<a href=\"http://www.openstreetmap.org/copyright\">www.openstreetmap.org/copyright</a>.</p>"
	"<p>The World Imagery is provided by ESRI, for more detail see 'Permitted Uses' in the Help menu or visit "
	"<a href=\"http://www.esri.com\">www.esri.com</a>.</p>"
	"<p>WED uses Qt " QTCORE_VERSION_STR " under the LGPL version 3. Source: <a href=\"http://download.qt.io\">download.qt.io</a>. "
	"To build WED with a modified Qt, see <a href=\"http://github.com/X-Plane/xptools\">github.com/X-Plane/xptools</a>.</p>"

	// Don't like how you have been acredited (or NOT acredited)?  FIX IT!  Change the code
	// here, submit a patch, or file a bug report.

	//Sorted alphabetically, no exceptions
	"<p>Thanks to Ben Supnik, Cristiano Maggi, Janos Laube, Marco Auer, "
	"Mathias Roedel, Martin Boehme, Michael Minnhaar, Tyler Young, Ted Greene, "
	"and everyone else who has contributed to WorldEditor's development.</p>";

class AboutText : public QLabel {
public:
	using QLabel::QLabel;
protected:
	// On the Mac the menu bar takes Cmd+C, unless the widget with the focus wants it. A QLabel can copy, but doesn't say so.
	bool	event(QEvent * e) override
	{
		if (e->type() == QEvent::ShortcutOverride && static_cast<QKeyEvent *>(e)->matches(QKeySequence::Copy))
		{
			e->accept();
			return true;
		}
		return QLabel::event(e);
	}
	void	changeEvent(QEvent * e) override
	{
		QLabel::changeEvent(e);
		if (e->type() != QEvent::PaletteChange || text().isEmpty()) return;
		const QString same = text();			// Qt gives links their color when it reads the text
		setText(QString());
		setText(same);
	}
};

static QDialog *	MakeAbout(QWidget * parent)
{
	QDialog * dialog = new QDialog(parent);
	dialog->setWindowTitle("About WED");

	QLabel * logo = new QLabel;
	logo->setPixmap(WED_Logo(128, parent->devicePixelRatioF()));

	QLabel * text = new AboutText(kText);
	text->setObjectName("text");
	text->setTextFormat(Qt::RichText);
	text->setWordWrap(true);
	text->setMinimumWidth(60 * text->fontMetrics().averageCharWidth());
	text->setTextInteractionFlags(Qt::TextBrowserInteraction);
	text->setOpenExternalLinks(true);

	QHBoxLayout * top = new QHBoxLayout;
	top->addWidget(logo, 0, Qt::AlignTop);
	top->addWidget(text);
	QVBoxLayout * all = new QVBoxLayout(dialog);
	all->addLayout(top);
	all->addWidget(WED_CloseButton(dialog));
	all->setSizeConstraint(QLayout::SetFixedSize);
	return dialog;
}

void	WED_ShowAbout(void)
{
	static QPointer<QDialog> sOpen;
	WED_ShowDialog(sOpen, MakeAbout);
}
