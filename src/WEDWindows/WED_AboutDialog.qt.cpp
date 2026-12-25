#include "WED_AboutDialog.h"
#include "WED_DialogUtils.qt.h"
#include "WED_Version.h"

#include <QDialogButtonBox>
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
	"<p>This software is available under an open license, for more info see "
	"<a href=\"http://developer.x-plane.com/code\">developer.x-plane.com/code</a>.</p>"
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

static QDialog *	MakeAbout(QWidget * parent)
{
	QDialog * dialog = new QDialog(parent);
	dialog->setWindowTitle("About WED");

	QLabel * logo = new QLabel;
	logo->setPixmap(WED_Logo(128, parent->devicePixelRatioF()));

	QLabel * text = new QLabel(kText);
	text->setObjectName("text");
	text->setTextFormat(Qt::RichText);
	text->setWordWrap(true);
	text->setMinimumWidth(60 * text->fontMetrics().averageCharWidth());
	text->setTextInteractionFlags(Qt::TextBrowserInteraction);
	text->setOpenExternalLinks(true);

	QDialogButtonBox * buttons = new QDialogButtonBox(QDialogButtonBox::Close);
	QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);

	QHBoxLayout * top = new QHBoxLayout;
	top->addWidget(logo, 0, Qt::AlignTop);
	top->addWidget(text);
	QVBoxLayout * all = new QVBoxLayout(dialog);
	all->addLayout(top);
	all->addWidget(buttons);
	all->setSizeConstraint(QLayout::SetFixedSize);
	return dialog;
}

void	WED_ShowAbout(void)
{
	static QPointer<QDialog> sOpen;
	WED_ShowDialog(sOpen, MakeAbout);
}
