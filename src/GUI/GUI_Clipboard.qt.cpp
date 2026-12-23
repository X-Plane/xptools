#include "GUI_Clipboard.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>

static const char * const	kTextMime = "text/plain";

// By GUI_ClipType
static vector<string>&	Mimes(void)
{
	static vector<string> mimes(1, kTextMime);
	return mimes;
}

//---------------------------------------------------------------------------------------------------------
// TYPE MANAGEMENT
//---------------------------------------------------------------------------------------------------------

void	GUI_InitClipboard(void)
{
}

GUI_ClipType	GUI_RegisterPrivateClipType(const char * clip_type)
{
	string mime = "application/x-wed-" + QString::fromUtf8(clip_type).toLower().toStdString();
	vector<string>& all = Mimes();
	GUI_ClipType ct = find(all.begin(), all.end(), mime) - all.begin();
	if (ct == all.size()) all.push_back(mime);
	return ct;
}

GUI_ClipType	GUI_GetTextClipType(void)
{
	return 0;
}

string	GUI_GetClipTypeMime(GUI_ClipType ct)
{
	return ct >= 0 && ct < Mimes().size() ? Mimes()[ct] : string();
}

//---------------------------------------------------------------------------------------------------------
// CLIPBOARD
//---------------------------------------------------------------------------------------------------------

// Not hasText(): that is also true for files and links.
static bool	Has(const QMimeData * d, GUI_ClipType ct)
{
	string mime = GUI_GetClipTypeMime(ct);
	return d && !mime.empty() && d->hasFormat(QString::fromStdString(mime));
}

static QByteArray	Get(const QMimeData * d, GUI_ClipType ct)
{
	if (!Has(d, ct)) return QByteArray();
	if (ct == GUI_GetTextClipType()) return d->text().toUtf8();		// whatever encoding the other program uses
	return d->data(QString::fromStdString(GUI_GetClipTypeMime(ct)));
}

bool	GUI_Clipboard_HasClipType(GUI_ClipType inType)
{
	return Has(QGuiApplication::clipboard()->mimeData(), inType);
}

void	GUI_Clipboard_GetTypes(vector<GUI_ClipType>& outTypes)
{
	outTypes.clear();
	for (GUI_ClipType ct = 0; ct < Mimes().size(); ++ct)
		if (GUI_Clipboard_HasClipType(ct)) outTypes.push_back(ct);
}

int		GUI_Clipboard_GetSize(GUI_ClipType inType)
{
	return Get(QGuiApplication::clipboard()->mimeData(), inType).size();
}

bool	GUI_Clipboard_GetData(GUI_ClipType inType, int size, void * ptr)
{
	const QMimeData * d = QGuiApplication::clipboard()->mimeData();
	if (!Has(d, inType)) return false;
	QByteArray data = Get(d, inType);
	if (data.size() != size) return false;
	memcpy(ptr, data.constData(), size);
	return true;
}

bool	GUI_Clipboard_SetData(int type_count, GUI_ClipType inTypes[], int sizes[], const void * ptrs[])
{
	QMimeData * d = new QMimeData;
	for (int n = 0; n < type_count; ++n)
	{
		const char * ptr = (const char *) ptrs[n];
		if (inTypes[n] == GUI_GetTextClipType())	d->setText(QString::fromUtf8(ptr, sizes[n]));
		else										d->setData(QString::fromStdString(GUI_GetClipTypeMime(inTypes[n])), QByteArray(ptr, sizes[n]));
	}
	QGuiApplication::clipboard()->setMimeData(d);		// which owns it now
	return true;
}

bool	GUI_GetTextFromClipboard(string& outText)
{
	QByteArray text = Get(QGuiApplication::clipboard()->mimeData(), GUI_GetTextClipType());
	if (text.isEmpty()) return false;
	outText.assign(text.constData(), text.size());
	return true;
}

bool	GUI_SetTextToClipboard(const string& inText)
{
	GUI_ClipType text = GUI_GetTextClipType();
	const void * ptr = inText.data();
	int sz = inText.size();
	return GUI_Clipboard_SetData(1, &text, &sz, &ptr);
}

//---------------------------------------------------------------------------------------------------------
// DRAG & DROP
//---------------------------------------------------------------------------------------------------------

bool	GUI_DragData_Adapter::NthItemHasClipType(int n, GUI_ClipType ct)
{
	string mime = GUI_GetClipTypeMime(ct);
	return n == 0 && !mime.empty() && mData.Has(mime);
}

int		GUI_DragData_Adapter::GetNthItemSize(int n, GUI_ClipType ct)
{
	return NthItemHasClipType(n, ct) ? mData.Get(GUI_GetClipTypeMime(ct)).size() : 0;
}

bool	GUI_DragData_Adapter::GetNthItemData(int n, GUI_ClipType ct, int size, void * ptr)
{
	if (!NthItemHasClipType(n, ct)) return false;
	vector<char> data = mData.Get(GUI_GetClipTypeMime(ct));
	if (data.size() != size) return false;
	copy(data.begin(), data.end(), (char *) ptr);
	return true;
}
