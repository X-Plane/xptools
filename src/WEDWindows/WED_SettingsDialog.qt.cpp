#include "WED_SettingsDialog.h"
#include "WED_DialogUtils.qt.h"
#include "WED_DocumentWindow.h"
#include "WED_Globals.h"
#include "WED_ToolOption.qt.h"
#include "GUI_Fonts.h"
#include "XQtApp.qt.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QOpenGLWidget>
#include <QPointer>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

// Each setting applies at once. WED_Document::WriteGlobalPrefs stores them when WED ends.

static void	EndAllOptions(void)				// of tools, in all windows. As WED_DocumentWindow::EndAllEdits
{
	QList<QPointer<QWidget>> all;			// what follows from a new value can delete some
	for (QWidget * w : QApplication::allWidgets()) all << w;
	for (QWidget * w : all)
		if (WED_ToolOption * option = dynamic_cast<WED_ToolOption *>(w)) option->EndEdit(true);
}

static void	RedrawAll(void)					// what WED draws itself, in all windows, and the tables, as they ask for their values when they draw
{
	for (QWidget * w : QApplication::allWidgets())
		if (QOpenGLWidget * gl = qobject_cast<QOpenGLWidget *>(w))				gl->update();
		else if (QAbstractItemView * view = qobject_cast<QAbstractItemView *>(w))	view->viewport()->update();
		else if (WED_ToolOption * option = dynamic_cast<WED_ToolOption *>(w))		option->Sync();
}

// Two buttons in a widget of their own, as Qt lets only one button per parent be on
static QWidget *	MakeChoice(int& setting, const char * name0, const char * text0, const char * name1, const char * text1)
{
	QWidget * row = new QWidget;
	QRadioButton * button0 = new QRadioButton(text0), * button1 = new QRadioButton(text1);
	button0->setObjectName(name0);
	button1->setObjectName(name1);
	(setting ? button1 : button0)->setChecked(true);
	QObject::connect(button1, &QRadioButton::toggled, button1, [&setting](bool on)
	{
		if (&setting == &gIsFeet)			// first, as the text in there is in the old unit
		{
			WED_DocumentWindow::EndAllEdits();
			EndAllOptions();
		}
		setting = on;
		RedrawAll();
	});

	QHBoxLayout * layout = new QHBoxLayout(row);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(button0);
	layout->addWidget(button1);
	layout->addStretch();
	return row;
}

static QCheckBox *	MakeCheck(int& setting, const char * name, const char * text)
{
	QCheckBox * box = new QCheckBox(text);
	box->setObjectName(name);
	box->setChecked(setting);
	QObject::connect(box, &QCheckBox::toggled, box, [&setting](bool on) { setting = on; });
	return box;
}

static QDialog *	MakeSettings(QWidget * parent)
{
	QDialog * dialog = new QDialog(parent);
	dialog->setWindowTitle("WED Preferences");

	QSpinBox * font_size = new QSpinBox;
	font_size->setObjectName("font_size");
	font_size->setRange(10, 18);
	font_size->setValue(gFontSize);
	font_size->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	QObject::connect(font_size, &QSpinBox::valueChanged, font_size, [](int size)
	{
		gFontSize = size;
		XQt_MakeSharedCurrent();			// the next line deletes textures
		GUI_SetFontSizes(gFontSize);
		RedrawAll();
	});

	// Not editingFinished: Qt doesn't send it when Esc closes the dialog. A map takes the address when the custom tiles are chosen in the menu.
	QLineEdit * tile_url = new QLineEdit(QString::fromStdString(gCustomSlippyMap));
	tile_url->setObjectName("tile_url");
	tile_url->setMinimumWidth(50 * tile_url->fontMetrics().averageCharWidth());
	tile_url->setToolTip("A new address is used once you choose View > Slippy Map > Custom again.");
	QObject::connect(tile_url, &QLineEdit::textChanged, tile_url, [](const QString& text) { gCustomSlippyMap = text.toStdString(); });

	QFormLayout * form = new QFormLayout;
	form->addRow("Length units:", MakeChoice(gIsFeet, "meters", "Meters", "feet", "Feet"));
	form->addRow("Info bar coordinates:", MakeChoice(gInfoDMS, "degrees", "DD.DDDDD", "dms", "DD MM SS"));
	form->addRow("Font size of map and tables:", font_size);
	form->addRow("Tile server custom URL:", tile_url);
	form->addRow("", MakeCheck(gOrthoExport, "ortho_dds", "Export orthophotos as .dds"));
	form->addRow("", MakeCheck(gModeratorMode, "moderator", "Moderator mode, until WED quits"));
	QVBoxLayout * layout = new QVBoxLayout(dialog);
	layout->addLayout(form);
	layout->addWidget(WED_CloseButton(dialog));
	return dialog;
}

void	WED_ShowSettings(void)
{
	static QPointer<QDialog> sOpen;
	WED_ShowDialog(sOpen, MakeSettings);
}
