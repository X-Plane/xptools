# Qt Widgets Part 6: Validation, Import, Gateway and Metadata Dialogs Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The five dialogs with tables and forms are Qt dialogs: validation results, apt.dat import, Gateway import, Gateway export, metadata update.

**Architecture:** Three small shared pieces carry them: `WED_SearchTable` (search field, `QTreeView`, sort and filter proxy), `WED_Download` (progress for one file from WED's cache) and `WED_DocDialog` (a `QDialog` that ends with its document). Reading, importing and packing stay in the existing `.cpp` files as functions without a window. The dialogs only show pages and call them.

**Tech Stack:** C++20, Qt 6.12.1 Widgets (static), QtTest, JsonCpp, cpp-httplib (already linked) as a fake Gateway in the tests, the MCP test scripts.

**Spec:** part 6 in `docs/superpowers/plans/2026-12-24-qt-widgets.md` ("Parts 5-11"): "Table dialogs. Validation, apt.dat import, Gateway import and export, metadata update. Adds multi-selection and header clicks to the view. *Accept:* the same selection and zoom from a validation row, the same imported document, and no upload in tests."

**Starts from:** part 5 complete. When this was written only its first task was committed (e83130a9c, 1f63b4a59). Part 6 can't start earlier: the old Preferences use classes that go here.

## Global Constraints

The maintainer's words, binding:
- "one of the goals is to remove local UI logic, and move towards idiomatic qt code in the UI layers. This new tasks is an example of that, if there are more opportunities like it, take them!" (The example: a real `QTreeView` instead of a flat table with own arrow keys.)
- Qt's default behaviour over workarounds that mimic the old WED. Differences are logged, not avoided. Real bugs (crash, lost work, wrong output) are fixed.
- Good looks matter. Fusion stays on Linux. Palette roles, no fixed colours, no assumed text size.
- "you can keep going, no need to stop for my review in between": decide open choices and log them in `docs/superpowers/qt-widgets/decisions.md` with how to reverse them.
- On the Gateway: "Importing an airport is fine, just make sure not to submit any new versions".

**Nothing is ever submitted to the real Gateway:**
- From Task 1 on a WED that was started with `--mcp`, `--mcp_port`, `--prefs` or `--xsystem` refuses to upload anywhere but to this computer.
- All the same, start every WED with `--gateway_api_url=http://127.0.0.1:<port>/`, also `W/baseline-WED`, which has no such guard. Without the option the address is the real Gateway.
- No real user name or password anywhere. The tests use `tester` and `not-a-password`.
- Automated tests use no network at all. For checks by hand `W/run-plan6/gwserver.py` hands out stored real answers and knows only GET. Reading from the real Gateway is allowed with few plain GETs.

Rules for the code:
- Branch `feat/qt_widgets`. No push, no rebase, nothing to `master`. One commit per task, or more.
- WED builds and runs after each task, on Linux, macOS and Windows. Only Linux can be tried here.
- Only the Qt modules Core, Gui, Widgets, OpenGL, OpenGLWidgets, so no Qt Network. Qt headers only in `*.qt.h` and `*.qt.cpp`.
- No `Q_OBJECT` in `src/`: the `WED` target has no AUTOMOC. Connect with lambdas, use `std::function` for callbacks.
- One user action is one undo step. Hold object IDs, not `WED_Thing *`, across anything in which the user can undo or delete. No alert or question while a command is open.
- `earth.wed.xml`, prefs, commands and map tools stay.
- Follow the rules above `XWinQtImpl` in `src/UI/XWin.qt.h`. No `exec()`, no `processEvents()`. So no `QProgressDialog` either: when modal, its `setValue` runs `processEvents()`. Every dialog must be gone before `XQt_Shutdown()`.
- `src/GUI` and `src/UI` learn nothing about WED.
- Text from a server is never shown as HTML: `Qt::PlainText` in labels, `toHtmlEscaped()` in tips.
- Match the code around you (tabs, `(void)`, `mName`). Touch only what the task needs. Unrelated bugs go into `docs/bug-punch-list.md`. Who fixes one that is listed deletes its entry and corrects the linked article in the same commit.
- Public repo: no home paths, user, machine or people's names in files, fixtures or commit messages. Real answers of the Gateway contain artists' names: never commit one.

How to build and test:
- `cmake --build build_Release --config Release`, then the same with `--target WEDQtTest`. Never `cmake.sh` or `conan`.
- Tests and WED only through `test/qt/headless.sh <wayland|x11> <program> [args]`, one run at a time. `build_Release/WEDQtTest aptImport` runs one test.
- WED only with scratch `--prefs` and `--xsystem`. X-Plane read-only. No `pkill` or `killall`.
- `W` below is `.superpowers/sdd/2026-12-24-qt-widgets`, which git ignores. `W/baseline-WED` is the old WED. `W/shots/6-*`, `7-*` and `16-*` to `22-*` show the old windows; `W/shots/tools` has the scripts that drove them. `W/run-plan6/gw` has real answers of the Gateway (LOWI, KSEA, SSXN, the airport list, the CSV) to look at.
- Lines may have moved. Go by the names.

## Review Focus

1. **The document closes, or WED quits, with any of these dialogs open, also in the middle of a download or upload:** no crash, no callback afterwards. `dialogEndsWithItsDocument` (rows added in Tasks 2 to 9).
2. **A row of the validation list whose objects were deleted, undone or replaced since:** what still exists is selected, nothing else, no crash. Text that is being typed in a property isn't lost. `validateRowAfterEdits`, `validateClickKeepsTypedText` (Task 4).
3. **A failed, broken or empty answer:** the dialog says what is wrong and stays; the document is unchanged and nothing is left to undo. `downloadStates` (Task 2), `gatewayPackImportFails` (Task 5), `gatewayImportFails` (Task 6), `gatewayExportFails` (Task 9).
4. **Sort and search before choosing:** the rows that are marked on the screen are the ones that are imported, in the same order as before. `aptImport` (Task 3), `gatewayImportSeveral` (Task 6).
5. **Esc, the close box, Return or a second document at the wrong time in the export dialog, or a slow connection:** no upload without the button, no second one by mistake, the scenery ID of a running one isn't lost, and the user's exported files stay. `gatewayExport`, `gatewayExportOtherDocument` (Task 9), `uploadTimeouts`, `gatewayExportKeepsOtherDSFs` (Task 7).

## Design

### Windows, and what replaces them

| Window | Today | New |
|---|---|---|
| Validation results | `WED_ValidateDialog` (`WEDCore/WED_ValidateList`) | modeless dialog with a `WED_SearchTable` |
| apt.dat import | `WED_AptImportDialog` | modal dialog with a `WED_SearchTable` |
| Gateway import | `WED_GatewayImportDialog` | modal dialog, `QStackedWidget`: download, airports, versions |
| Gateway export | `WED_GatewayExportDialog` (`GUI_FormWindow`) | modal dialog, `QStackedWidget`: `QFormLayout`, result |
| Metadata update | `WED_UpdateMetadataDialog` (`GUI_FormWindow`) | modal dialog with one `WED_Download` |

What Qt does instead of code of ours: selection with Shift and Ctrl, keyboard, column widths, sorting by header (`WED_AptTable`, `WED_VerTable`, `WED_ICAOTable`); which buttons and labels are visible in which phase (`DecorateGUIWindow`); field layout and focus (`GUI_FormWindow`).

`QWizard` was considered for the Gateway import. Its pages have fixed Back, Next and Finish semantics, but one airport leads to the versions and several lead straight to the import. A stack is simpler.

### Choices

**1. The validation list doesn't hold back an export; its words change instead.** Errors block an export, as today. Warnings don't: the user manual says so. But the old button "Waive warnings & proceed" promised a choice that didn't exist, as the export had already run. Options:
- the list waits, and the export runs when the user agrees: splits `WED_DoExportPack` and `WED_DoExportApt` in two halves, with the global export target between them, and the MCP server can't answer it;
- a question before each export with warnings: nearly every scenery has some, so everyone gets one more click each time;
- **chosen:** no such button. A line above the list says "Nothing was exported: fix the errors first." or "These are only warnings. They don't stop the export."

The Gateway export keeps its own question about warnings, before anything is sent. To reverse: `ConfirmMessage` in the two export functions between `WED_ValidateApt` and the export.

**2. The validation list is modeless.** So the user can fix a problem, look at the map and take the next row. There is one list at a time: the next Validate or export removes the old one first. Like About it belongs to the window that the user is in, normally the document's, and it ends with its document. While it is the active window, keys go to the list; on Windows and Linux the document's menu works all the same, on a Mac its commands are grey until the document is clicked (decision 42). As a click on a row changes the selection, it first saves text that is being typed in the property table; that would be lost otherwise. Rows hold object IDs. A row whose objects are gone selects nothing and leaves the selection alone. To reverse: `setModal(true)`.

**3. A search drops the selection of the rows that it hides.** That is Qt's default (tried: LOWI and KSEA selected, search "lowi", search cleared: only LOWI is still selected). The old list kept them, invisible. This matters when importing several airports: to choose two with different names, sort or scroll and use Ctrl, or search for both at once ("lowi ksea" finds both, as any word may match). A label counts what is selected, so nothing is imported unseen. The alternative is a column of check boxes, which survive a search. To reverse: make column 0 checkable in `WED_SearchTable` and let `Selected()` read the checks.

**4. `QStandardItemModel`, not a model of our own.** Measured with the real list of 41358 airports and 5 columns, without a real screen:

| | own table model | `QStandardItemModel` |
|---|---|---|
| Filling | in place | 35 ms, 40 MB |
| First picture, sorted | 127 ms | 253 ms |
| Search for one letter (24199 rows match) | 147 ms | 152 ms |
| Search for more letters | 11-23 ms | 12-26 ms |
| Clearing the search | 84 ms | 170 ms |
| Sorting by a header | 42-92 ms | 101-183 ms |

The slower one is fast enough. What the user does wait for is reading the list: the file has 21 MB, and JsonCpp needs 0.4 s for it, plus 0.1 s to free it, on the main thread. The old WED waits the same. The dialog says "Reading the list of airports..." meanwhile. No thread for that.

**5. The search works as before:** words separated by blanks, a row matches if **any** word is in one of its searchable columns, upper and lower case are the same. It uses `filter_match`, as the library panel does. Searchable are ID, name and codes, not dates and artists. Empty cells sort last in both directions, as before; that needs a small `lessThan`.

**6. Downloads: one widget polls the file cache.** `gFileCache` only advances when it is asked, on the main thread, and it owns the transfers. So `WED_Download` has a `QTimer` as a member, and when the widget is gone nothing can call back. An unfinished transfer stays in the cache and is used next time. After a failure the cache refuses the same address for 60 seconds ("cooling"). Until now the dialogs hung or went on without the file. Now the widget goes on asking after a failure: it shows the reason with the countdown of the cache, and then the next try starts by itself. `failed` only lets a dialog show Back. Cancel works all the time. One failure isn't retried: if the file can't be saved, the cache calls it available with a text, and would give a broken file as good the next time.

**7. A dialog ends with its document, at once.** Tried: when the parent window is hidden and will be deleted later, a child dialog stays visible, and its timers still fire. So `WED_DocDialog` listens to the document and does `delete this` on `msg_DocumentDestroyed`. This is safe: a document can't close while an alert or question is open (`XWin::IsBusy`), so no function of the dialog is on the stack then. Deleting a listener during a broadcast is allowed (`GUI_Broadcaster::BroadcastMessage`).

**8. Application-modal, shown with `show()`.** No nested loop, so `execute_command` of the MCP server returns, as before. Not window-modal: on a Mac that makes a sheet. As before, MCP tools still work while such a dialog is open and can change the document. So the dialogs keep the airport's ID and stop with a message if it is gone.

`WED_AptImport` itself still shows its alert about problems inside the open command, for all its callers. That is old: put it into the bug list, don't change it here.

**9. Gateway import: everything is read before the document changes.** Order: download all packs, decode all, ask the question about X-Plane 11 exclusion zones **once** for all, then one command "Import Scenery Pack". Until now the question came once per airport, with the command open. A failure undoes all and is shown; until now the window just vanished. The order of creating objects, and the point where exclusion zones are deleted (after each airport), stay as they are. So the document is the same.

**10. Gateway export: closing is refused while the upload runs.** Otherwise the new scenery ID is lost, and the next upload has the wrong parent. Quitting still ends it. It can't last forever: `curl_http_get_file` gives up after 30 s without progress, also while it connects, and after 180 s without an answer once everything is sent.
- New: sent bytes count as progress, and the longer wait for the answer. Until now only *downloaded* bytes counted, so a slow upload was cut off after 30 s, perhaps after it had arrived.
- If it isn't certain that nothing arrived, the error says so and tells the user to look at the Gateway first. Else "Back" invites a second submission.

**11. The metadata update asks nothing.** The user has just chosen the command, it only fills in empty values, and it can be undone. The result stands in the dialog. An airport that isn't in the CSV is said to be missing; today that counts as a success if the airport had no 2D/3D label yet.

**12. "Date Uploaded" shows the date of the upload.** The old column with that title showed `dateAccepted` (`ChooseDate` in `WED_VerTable.cpp`), as `YY-MM-DD HH:MM:SS`. The upload date was never known: the code reads `dateUpload`, but the Gateway sends `dateUploaded`. Now it is `dateUploaded`, as `2021-11-25 05:19`. Versions that were neither accepted nor approved stay hidden, as before.

**13. The comment may have several lines and any characters,** as it is a `QPlainTextEdit`. It goes into the JSON and `README.txt` as UTF-8. A blind check of what the Gateway makes of a line break isn't possible without an upload; the old code has a comment that hints at line breaks in the field too.

**14. Who may upload.** The guard is in the function that sends, not in the tests: options of WED in, allowed or refused out. A user's WED has none of the four options. Whoever starts WED with his own `--prefs` or `--xsystem` can't submit from it; the message says why. An empty `--gateway_api_url`, for example from an unset variable, leads nowhere instead of to the real Gateway.

**15. A Gateway export leaves the package's own files alone.** By reading, it deletes DSFs that the user exported before, as it takes its own few tiles for the package's whole export. Task 7 shows the loss with a test first, then fixes it.

### Tests without the network

- **Fake Gateway:** `httplib::Server` in a thread of `WEDQtTest --wed`, on a free port of 127.0.0.1. `RunWED` always passes its address as `--gateway_api_url`. It makes its answers itself: 41000 airports, versions, packs, errors; and it records each upload.
- **The CSV and the runway file (CIFP) have fixed addresses.** They don't follow `--gateway_api_url`. So `RunWED` puts both into the cache before WED starts. The cache is in the user's own folder on Windows and the Mac, where `XDG_CACHE_HOME` does nothing. For this WED gets an option `--cache=<folder>`, next to `--prefs` and `--xsystem`.
- **Guards:** Choice 14 in WED itself. `RunWED` also sets `http_proxy`, `https_proxy` and `all_proxy` to `http://127.0.0.1:1` and `no_proxy` to `127.0.0.1`, so what still wants to go out fails. Each test that can send checks the address before its first key or click.
- **What is in the cache can't be made slow.** So tests of a download in progress use an airport of their own, and those with the CSV close the document before the first question to the cache.
- **Recorded answers** were considered instead of made ones. They contain names, and the pack of a real airport is large. Real packs are compared with the old WED by hand in Task 6, from a local server.

Real answers, read once for this plan: `/airports` is `{"total": n, "airports": [...]}` with 41358 entries, many fields null. 2037 are deprecated, 67 closed for submissions, 184 have an accepted version that isn't approved. `/airport/LOWI` is `{"airport": {..., "scenery": [...]}}`, 2 kB. `/scenery/88034` is `{"scenery": {..., "masterZipBlob": base64}}`, 80 kB; the zip has `LOWI.dat`, `LOWI.txt` and `LOWI_Scenery_Pack.zip`. An unknown airport gives 404 with the plain text "No scenery found". The CSV has 3 MB, the runway file 0.9 MB. Each took 0.1 to 0.4 s, the list 1.7 s.

### What the MCP server relies on

- **Today:** no script opens one of these windows. `test_parity.py` and `test_phase3.py` call the tools `validate`, `export_apt` and `export_pack`. `test_phase3.py` validates for the Gateway once, which reads the runway file from the real server (no login, nothing is sent). `launch()` in `wed_mcp.py` isolates neither the cache nor the Gateway's address.
- **From Task 1 on** `launch()` passes a cache folder with a runway file of one line, and `--gateway_api_url=http://127.0.0.1:1/`. So these scripts need no network, and nothing that they start can upload. The old WED ignores options that it doesn't know.
- `validate`, `export_pack` and the parity scripts use `skipErrorDialog = true` and never see these windows. That stays.
- `execute_command` with `wed_Validate`, `wed_ExportPack` or `wed_ExportApt` opens the list. It is modeless now and doesn't block anything.
- Alerts, questions and file pickers inside these dialogs still go through `gPlatformModalHooks` and are answered.
- `execute_command` asks the application, not the menu, so the Mac's rule about commands under a dialog doesn't stop it.
- Under MCP a dialog of ours is still not answered by anything. The note in `wed-mcp.md` stays, with new names.

### What was tried

A throwaway program (`W/run-plan6/proto6.cpp`) with the same Qt and `QT_QPA_PLATFORM=offscreen`: the times and the selection above; a modal dialog with `show()` is the active modal window at once; with `reject()` overridden, Esc **and** the close box are refused; the timers of a child dialog fire until it is deleted. A page that stops its timer in `hideEvent` is stopped at once by Esc, by the close box and by another page of the stack, and starting it before the dialog is shown works (`proto7.cpp`). `gwserver.py` answers GET, and PUT and POST with 501. The real Gateway was read as listed above.

**Nobody has tried yet, so do it early:**
1. (Task 1) The proxy guard inside WED, and `httplib` with `WEDQtTest`'s event loop. With WED's curl alone it gives the expected error.
2. (Task 2) A modal dialog in front of a real document window on Wayland and X11, deleted by its document.
3. (Task 3) The layout of the search table on a real screen, light, dark and scaled; column widths with 41000 rows.
4. (Task 4) Clicking between the modeless list and the map: which one is active, and where keys go. Whether a click in the list saves the typed text.
5. (Task 6) Whether a text that is set and drawn with `repaint()` reaches the screen on Wayland before half a second of work. A real pack imported in the old and the new WED, compared.
6. (Task 7) The loss of the exported DSFs. The new timeouts.
7. (Task 8) An airport without errors for the Gateway.
8. (Task 9) The whole upload against the fake server. The old one was never seen running for the baseline.
9. (Task 10) The second try after a real minute of countdown; the tests use made answers for it. A full `apt.dat` of X-Plane: only the list was measured, not reading the file, which doesn't change.

### What goes

- Files: `WEDCore/WED_ValidateList.{h,cpp}`, `WEDImportExport/WED_AptImportDialog.{h,cpp}`, `WED_AptTable.{h,cpp}`, `WED_VerTable.{h,cpp}`, `WED_ICAOTable.{h,cpp}`, `GUI/GUI_FormWindow.{h,cpp}`, `GUI/GUI_Label.{h,cpp}`.
- In others: `btn_Push` in `GUI_Button`, `GUI_TextField::SetPasswordChar`, `GUI_FilterBar::ClearFilter`; `push_buttons.png`, `exclaim.png` with their lines in `WED.rc` and `WED.cmake`.
- Switches that are 0 today and are tied to the old windows: `TEST_AT_START`, `BULK_SPLAT_IO` with `Iterate_JSON_One_Airport`, and the branch without `ALLOW_MULTI_IMPORT`. Name them in the report. `SPLAT_CURL_IO`, `KEEP_UPLOAD_MASTER_ZIP`, `SAVE_ON_HDD`, `GATEWAY_IMPORT_MODE` and `GATEWAY_IMPORT_FEATURES` stay and move with their code.
- **Before deleting each, search `src`, `test`, `cmake` and `scripts` for its name.** The list is from before part 5 was complete. `GUI_Label`, `btn_Push` and `push_buttons.png` need part 5's Preferences first.
- These stay, as the property pane uses them: `GUI_FilterBar`, `GUI_SimpleTableGeometry`, `GUI_TextTableHeader`, `GUI_Header`, `header.png`. `GUI_ScrollerPane`, `GUI_Destroyable`, `GUI_Button`, `gradient.png` have other users too.

### What users notice (for the report)

- All five look like the system's programs, light or dark, with its text size. Arrow keys, Page Up, Ctrl+A and typing work in the lists, double-click or Return goes on, Esc closes.
- Validation: the list stays open while you work on the map. Columns for kind, airport and problem. A double-click zooms. Errors come first. The button "Waive warnings & proceed" is gone; it did nothing. While the list is the active window, keys such as Ctrl+Z and Delete don't reach the document: click the map first, or use the menu (on a Mac the menu is grey then).
- A search deselects what it hides. The number of selected rows is shown.
- Gateway import: errors are shown instead of the window vanishing. One question about X-Plane 11 zones instead of one per airport. Cancel also works during the download. The upload date is right, and the newest version is on top instead of the one accepted last. In moderator mode WED no longer freezes while it asks about each accepted pack.
- Gateway export: the window can't be closed during the upload. Comments with several lines. What the upload adds to the metadata can be undone. A slow upload isn't cut off after 30 seconds. If it is uncertain whether an upload arrived, WED says so. The DSFs that were exported before stay.
- No network: a message, a countdown and another try, instead of a crash.
- Metadata update starts at once, without a question, and says so if the airport is unknown.
- WED refuses to upload if it was started with `--prefs`, `--xsystem` or `--mcp`.

---

### Task 1: No upload from a test WED, and a fake Gateway

**Files:**
- Modify: `src/WEDImportExport/WED_GatewayExport.{h,cpp}`, `src/WEDFileCache/WED_FileCache.{h,cpp}`, `src/WEDCore/WED_AppMain.cpp`, `test/mcp/wed_mcp.py` (`launch`), `cmake/WED.cmake`
- Create: `test/qt/FakeGateway.h`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces (produced):**

```cpp
// WED_GatewayExport.h
string	WED_GatewayUrlFor(const CmdLine& args);		// without --gateway_api_url the real one; with an empty one "http://127.0.0.1:1/", never the real one
string	WED_UploadRefusal(const CmdLine& args);		// why this WED may not upload; empty if it may
// The only place that sends. Null and a text if WED_UploadRefusal says no.
curl_http_get_file *	WED_SendToGateway(const string& request, vector<char> * answer, string& error);

// WED_FileCache.h
void	init(const string& folder = string());		// empty: the user's own
```

```cpp
// test/qt/FakeGateway.h: a Gateway for the tests, on a free port of 127.0.0.1
struct FakeGateway {
	FakeGateway(void);									// starts it; ends with the object
	string				Url(void) const;				// "http://127.0.0.1:<port>/"
	void				SeedCache(const QDir& cache);	// CSV and runway file, with .cache_object_info, not expired
	std::atomic<bool>	hold;							// answers wait while this is true; they stop waiting when the server ends
	std::atomic<int>	upload_status;					// of the next uploads, 200 at first
	string				upload_answer;					// {"sceneryId": 4711} at first; set it only while nothing is sent
	vector<string>		Requests(void);					// "GET /airports" and so on; locks
	vector<string>		Uploads(void);					// their bodies; locks
};
```

- [ ] **Step 1: Write the failing test** in `WEDTests`, the class without a running WED, so nothing can be sent even if the guard is broken:

```cpp
	void uploadOnlyToThisComputerInTests()
	{
		auto args = [](std::vector<const char *> a) { a.insert(a.begin(), "WED"); return CmdLine(int(a.size()), const_cast<char **>(a.data())); };
		const string real = WED_URL_GATEWAY "apiv1/";
		QCOMPARE(WED_GatewayUrlFor(args({})), real);
		for (const char * empty : { "--gateway_api_url", "--gateway_api_url=" })
			QCOMPARE(WED_GatewayUrlFor(args({ empty })), string("http://127.0.0.1:1/"));
		QVERIFY(WED_UploadRefusal(args({})).empty());					// a user's WED
		QVERIFY(WED_UploadRefusal(args({ "--package=x" })).empty());
		for (const char * test : { "--mcp", "--mcp_port=8088", "--prefs=p", "--xsystem=x" })
		{
			QVERIFY(WED_UploadRefusal(args({ test })).find(real) != string::npos);
			for (const char * here : { "http://127.0.0.1:8000/", "http://localhost/", "https://127.0.0.1/apiv1/" })
				QVERIFY(WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + here).c_str() })).empty());
			for (const char * away : { "http://127.0.0.1.example.com/", "http://127.0.0.1@example.com/", "http://127.0.0.1:80@example.com/", "http://localhost.example.com/", "http://example.com/127.0.0.1/", "ftp://127.0.0.1/" })
				QVERIFY(!WED_UploadRefusal(args({ test, (string("--gateway_api_url=") + away).c_str() })).empty());
		}
	}
```

- [ ] **Step 2: Run** `uploadOnlyToThisComputerInTests`. Expected: the build fails without the functions.
- [ ] **Step 3: The guard.** An address is on this computer if after `http://` or `https://` comes exactly `127.0.0.1` or `localhost`, then at most `:` and digits, then `/` or the end. The text: "This WED was started for a test (--mcp, --prefs or --xsystem). It uploads only to this computer, not to <address>.".
  - `WED_get_GW_api_url()` becomes `WED_GatewayUrlFor(gApplication->args)`.
  - `WED_SendToGateway` asks `WED_UploadRefusal(gApplication->args)` first. The old `WED_GatewayExportDialog::Submit` sends through it, and also asks at its very start: then an alert with the text, and nothing else happens.
- [ ] **Step 4: The fake Gateway.** `httplib::Server` in a thread.
  - Answers: `GET /airports` (`{"total": n, "airports": [...]}` with 41000 made airports `X00000` and on, "Test Field <n>"; other tasks add special ones), `/status/<n>` with that status and the text "test", `/file` with 1000 bytes, `PUT` and `POST /scenery` as set. Everything else: 404 and the plain text "No scenery found", as the real one.
  - The CSV has the header `airport_id,city,country,faa_code,iata_code,icao_code,state,region_code,datum_lat,datum_lon,transition_alt,transition_level` and the airports `XTST` "Testville" and `XGWA` "Alphaville". The runway file has one line: `2610 - effective 2026 October 01 - Runway Pavement End Coordinates`.
  - `SeedCache` writes `scenery_packs/airport_metadata.csv` and `scenery_packs/runway_coordinates.txt`, each with a partner `<file>.cache_object_info`: `{"domain": 1, "last_time_modified": <now>}` (1 is `cache_domain_metadata_csv`). `WED_FileCache::init` deletes a file without its partner.
- [ ] **Step 5: `--cache=<folder>`:** `gFileCache.init(app.args.get_value("--cache"))`. That folder itself is used then. Add it to the comment above `prefs_override` in `WED_AppMain.cpp`.
- [ ] **Step 6: The test program.** In `RunWED`, before `WED_Main`: start the server into `static FakeGateway * sGateway` (null in tests without a running WED), seed the cache, add `--cache=` and `--gateway_api_url=` to `args` (its size and `count` are fixed at 3 today), set `http_proxy`, `https_proxy`, `all_proxy` to `http://127.0.0.1:1` and `no_proxy` to `127.0.0.1`. End the server after `WED_Main`.
  - The confirm hook of `kHooks` returns `sConfirmAnswer` (0 at first; `init()` puts it back), appends its text to `sConfirms`, and to `sConfirmInCommand` whether an open document has `IsCommandOpen()`.
  - `#if HAS_GATEWAY` round what needs it, as elsewhere.

```cpp
	void nothingLeavesThisComputer()
	{
		QCOMPARE(WED_get_GW_api_url(), sGateway->Url());
		vector<char> answer;
		curl_http_get_file get("https://gateway.invalid/none", &answer);		// never a real name: the guard may be broken
		QTRY_VERIFY(get.is_done());
		QVERIFY(!get.is_ok());
		QCOMPARE(get.get_error(), int(CURLE_COULDNT_CONNECT));				// to the proxy. Without it: COULDNT_RESOLVE_HOST
	}
```

- [ ] **Step 7: `launch()` in `wed_mcp.py`** makes a cache folder in its scratch folder, with the same one-line runway file and partner, and passes `--cache=` and `--gateway_api_url=http://127.0.0.1:1/`. Until now `test_phase3.py` read the runway file from the real server.
- [ ] **Step 8: Run** both tests, `gatewayAndValidateWindowsClose`, `dialogEndsWithItsDocument` and MCP phase 3 (`test/qt/headless.sh wayland python3 test/mcp/test_phase3.py build_Release/WED`). Expected: all pass, `0 failure(s)`. Without the proxy variables `nothingLeavesThisComputer` must fail: try it once.
- [ ] **Step 9: Commit** `Gateway: a WED started for a test uploads only to this computer; a fake Gateway for the tests`.

---

### Task 2: Download widget, metadata update

**Files:**
- Create: `src/WEDImportExport/WED_Download.qt.{h,cpp}`, `src/WEDImportExport/WED_MetadataDialog.h`, `WED_MetadataDialog.qt.cpp`
- Modify: `src/WEDWindows/WED_DialogUtils.qt.{h,cpp}`, `src/WEDImportExport/WED_MetadataUpdate.{h,cpp}`, `WED_MetaDataDefaults.{h,cpp}`, `cmake/WED.cmake`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `FakeGateway`, `sGateway`; in the tests `ShownDialog()`, which part 5 made; `WED_ShowDialog(QPointer<QDialog>& open, make)`.
- Produces:

```cpp
// WED_DialogUtils.qt.h
// A dialog about one document. It is deleted at once when the document closes; mDoc is always valid.
class WED_DocDialog : public QDialog, public GUI_Listener {
public:
	WED_DocDialog(QWidget * parent, WED_Document * doc);
	void	ReceiveMessage(GUI_Broadcaster * inSrc, intptr_t inMsg, intptr_t inParam) override;
protected:
	WED_Document *	mDoc;
};

// WED_Download.qt.h
// Shows the progress of one file from WED's file cache, and gets it. After a failure it says why, counts down and tries again by itself.
// It stops when it is hidden: with its dialog, or as a page of a stack. So nothing starts after Cancel.
class WED_Download : public QWidget {
public:
	explicit WED_Download(QWidget * parent = nullptr);
	// `done` gets the path of the file. It is called once, from the event loop, never from inside Start. It may call Start again, or
	// delete this widget. `failed` may do the same. A second Start replaces the first.
	void	Start(const WED_file_cache_request& request, const QString& what, std::function<void(const string& path)> done);
	void	Stop(void);							// no callback after this
	void	ShowText(const QString& text);		// stops, and shows only this
	std::function<void(void)>	failed;			// at the first failure after a Start, to change buttons; `done` can still come. Can be empty.
	static std::function<WED_file_cache_response(const WED_file_cache_request&)>	sAsk;		// for tests; empty: gFileCache
};
WED_file_cache_request	WED_MetadataCSVRequest(void);

// WED_MetaDataDefaults.h: in_table says whether the CSV has the airport. The return value stays, others use it.
bool	fill_in_airport_metadata_defaults(WED_Airport & airport, const string& file_path, bool * in_table = nullptr);
bool	fill_in_airport_metadata_defaults(WED_Airport & airport, const CSVParser::CSVTable & table, bool * in_table = nullptr);

// WED_MetadataDialog.h, no Qt headers
void	WED_ShowMetadataDialog(WED_Document * doc, int airport);		// the object's ID
```

- [ ] **Step 1: Write the failing tests.**

```cpp
	void downloadStates()
	{
		WED_Download box;
		box.show();
		QLabel * text = box.findChild<QLabel *>("text");
		int done = 0, failed = 0;
		box.failed = [&] { ++failed; };
		auto start = [&](const string& path) { box.Start(TestRequest(path), "test", [&](const string&) { ++done; }); };
		start("file");										// through the real cache and server
		QCOMPARE(done, 0);									// not from inside Start
		QTRY_COMPARE(done, 1);
		start("status/500");
		QTRY_COMPARE(failed, 1);
		QTRY_VERIFY(text->text().contains("500") && text->text().contains("wait"));		// the reason stays, with the countdown

		vector<WED_file_cache_response> script;				// the cache's answers, the last one again and again
		size_t asked = 0;
		QScopeGuard off([] { WED_Download::sAsk = nullptr; });
		WED_Download::sAsk = [&](const WED_file_cache_request&) { return script[std::min(asked++, script.size() - 1)]; };
		auto play = [&](vector<WED_file_cache_response> s) { script = s; asked = 0; done = failed = 0; start("x"); };
		const WED_file_cache_response loading(40, "", cache_error_type_none, "", cache_status_downloading), ok(-1, "", cache_error_type_none, "/x", cache_status_available),
			error(0, "broken", cache_error_type_server_side, "", cache_status_error), cooling(-1, "please wait: 5", cache_error_type_none, "", cache_status_cooling),
			unsaved(100, "could not be saved", cache_error_type_disk_write, "/x", cache_status_available);
		play({ loading, error, cooling, cooling, loading, ok });			// the next try by itself
		QTRY_COMPARE(done, 1);
		QCOMPARE(failed, 1);
		play({ unsaved });									// "available", but there is no whole file
		QTRY_COMPARE(failed, 1);
		QTest::qWait(300);
		QVERIFY(done == 0 && asked == 1);					// this one doesn't try again
		play({ loading });
		QTest::qWait(150);
		box.hide();
		script = { ok };
		QTest::qWait(300);
		QCOMPARE(done, 0);
	}

	void updateMetadata()
	{
		Doc doc = NewDoc();
		FILL(doc);
		SelectAirport(doc, "XTST");								// sets the airport ID, without ICAO and FAA codes, and selects it
		auto apt = [&] { return WED_GetCurrentAirport(doc.d); };	// not kept across the undo
		WED_DoUpdateMetadata(doc.d);
		QPointer<QDialog> dialog = ShownDialog();
		QVERIFY(dialog && dialog->isModal());
		QTRY_VERIFY(dialog->findChild<QLabel *>("text")->text().contains("updated"));
		QCOMPARE(apt()->GetMetaDataValue(wed_AddMetaDataCity), string("Testville"));
		QTest::keyClick(dialog, Qt::Key_Escape);
		QTRY_VERIFY(!dialog);
		doc.d->GetUndoMgr()->Undo();
		QVERIFY(!apt()->ContainsMetaDataKey(wed_AddMetaDataCity));
		QVERIFY(sAlerts.isEmpty());
	}
```

  - `TestRequest(path)`: domain `cache_domain_airports_json`, folder prefix `test`, address `sGateway->Url() + path`.
  - Second part of `updateMetadata`, with the ID `XNONE` and an airport that has no `gui_label`: "There is no metadata for XNONE. Check the Airport ID.", nothing new to undo, still no `gui_label`. Today this reports success, as the function also sets that label and returns true for it.
  - `gatewayAndValidateWindowsClose` and `dialogEndsWithItsDocument`: they look for the new `XWin` **or** `QDialog`, whatever the command opened; `GUI_Timer::Stop` is only for an `XWin`. The CSV is in the cache, so it can't be made slow. For the row "metadata" close the document right after the command, before the event loop runs: the first question to the cache is waiting then and must not come.
- [ ] **Step 2: Run** them. Expected: the build fails without the classes.
- [ ] **Step 3: `WED_DocDialog`:** `delete this` on `msg_DocumentDestroyed`. A document can't close while an alert or question is open, so no function of the dialog is on the stack.
- [ ] **Step 4: `WED_Download`.** A `QLabel` "text" (`Qt::PlainText`, word wrap) and a `QProgressBar` "bar". A `QTimer` member asks every 100 ms, the first time after 0 ms.
  - `downloading`: `out_download_progress` below 0 is the number of kB received, without a known size: range 0 to 0, the number in the text. From 0 on it is per cent.
  - `available` with an empty `out_error_human`: stop, move `done` out of the member, call it, touch nothing afterwards.
  - `available` with a text: the file could not be saved. Show it, call `failed`, stop. The next question would give a broken file as good.
  - `error`: keep `out_error_human`, call `failed` if it is the first since `Start`, **go on asking**.
  - `cooling` (60 seconds after an error): show the kept error and below it `out_error_human` with its countdown; go on asking. The cache then starts the next try by itself.
  - `hideEvent`, if not `spontaneous()`: `Stop()`.
- [ ] **Step 5: Metadata.** `WED_DoUpdateMetadata` keeps its check and calls `WED_ShowMetadataDialog`. Title "Update Airport Metadata", application-modal, one `WED_Download`, one button: Cancel, then Close. When the CSV is there: `Fetch` the airport; if it is gone, "The airport is gone.". Else the command "Update <ID>'s Metadata" with `StateChanged()` first. With `in_table`: commit, "The metadata of <ID> was updated. Existing values were kept.". Without: `AbortCommand`, the text from Step 1. Remove the old class, its `InterpretNetworkError` and what only they used. `WED_DoInvisibleUpdateMetadata` stays.
- [ ] **Step 6: Run** the tests of Step 1 on `wayland` and `x11`. Expected: all pass.
- [ ] **Step 7: Commit** `Metadata update: a Qt dialog that survives a failed download`. In the same commit, in `docs/bug-punch-list.md`: the entries about the failed CSV and `cache_status_cooling` now name only the export; "Airport metadata edits bypass undo" loses "Update Metadata can't be undone", as the test shows that it can.

---

### Task 3: Search table, apt.dat import

**Files:**
- Create: `src/WEDWindows/WED_SearchTable.qt.{h,cpp}`, `src/WEDImportExport/WED_AptImportDialog.qt.cpp`
- Modify: `src/WEDImportExport/WED_AptImportDialog.h`, `WED_AptIE.cpp` (`WED_DoImportApt`), `cmake/WED.cmake`
- Delete: `src/WEDImportExport/WED_AptImportDialog.cpp`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_DocDialog(parent, doc)` with `mDoc`; `WED_ShowDialog(QPointer<QDialog>& open, make)`.
- Produces:

```cpp
// WED_SearchTable.qt.h: a list with a search field above it and the number of rows below. Children "search", "list", "count".
class WED_SearchTable : public QWidget {
public:
	WED_SearchTable(const QStringList& titles, int search_columns, QWidget * parent = nullptr);		// it searches the first ones
	void					SetRows(const vector<QVariantList>& rows);		// numbers sort as numbers. Clears search and selection.
	QStandardItemModel *	Rows(void);
	QTreeView *				List(void);
	vector<int>				Selected(void) const;				// rows of Rows(), ascending, whatever the order on the screen
	void					Select(const vector<int>& rows);	// clears the search first
	std::function<void(bool by_search)>	changed;				// the selection. by_search: only because the search hid rows
};

// WED_AptImportDialog.h, no Qt headers
void	WED_ShowAptImport(WED_Document * doc, WED_Archive * archive, WED_MapPane * map, const string& path, AptVector& apts);		// takes apts
```

- [ ] **Step 1: Write the failing tests.** Helpers: `Search(dialog, text)`, `Row(dialog, text)` (the index in the view whose column 0 is `text`), `Click(dialog, text, modifiers)` with real mouse events in the viewport. `kHooks.get_multi_file_path` returns a list that the test sets, as part 5 did for the folder.

```cpp
	void searchTable()
	{
		WED_SearchTable table({ "ID", "Name", "Size" }, 2);
		vector<QVariantList> rows = { { "B", "beta one", 10 }, { "a", "alpha", 9 }, { "", "gamma", 100 }, { "D", "Beta two", 2 } };
		table.SetRows(rows);
		table.show();
		int by_user = 0, by_search = 0;
		table.changed = [&](bool s) { ++(s ? by_search : by_user); };
		auto shown = [&] { QStringList l; auto * m = table.List()->model(); for (int r = 0; r < m->rowCount(); ++r) l << m->index(r, 1).data().toString(); return l; };
		table.List()->sortByColumn(0, Qt::AscendingOrder);
		QCOMPARE(shown(), QStringList({ "alpha", "beta one", "Beta two", "gamma" }));		// empty last
		table.List()->sortByColumn(0, Qt::DescendingOrder);
		QCOMPARE(shown(), QStringList({ "Beta two", "beta one", "alpha", "gamma" }));
		table.List()->sortByColumn(2, Qt::AscendingOrder);
		QCOMPARE(shown(), QStringList({ "Beta two", "alpha", "beta one", "gamma" }));		// 2, 9, 10, 100
		table.Select({ 0, 1 });
		QCOMPARE(table.Selected(), vector<int>({ 0, 1 }));
		QVERIFY(by_user > 0 && by_search == 0);
		by_user = 0;
		QLineEdit * search = table.findChild<QLineEdit *>("search");
		search->setText("BETA gamma");						// any word
		QCOMPARE(shown().size(), 3);
		QCOMPARE(table.Selected(), vector<int>({ 0 }));
		QVERIFY(by_user == 0 && by_search > 0);
		search->setText("100");								// not a searchable column
		QCOMPARE(shown().size(), 0);
		table.Select({ 3 });
		QVERIFY(search->text().isEmpty());
		QVERIFY(table.findChild<QLabel *>("count")->text().contains("1 of 4"));
	}
```

  `aptImport`: a file with three airports, `XAAA` "Zulu", `XBBB` "Mike", `XCCC` "Alpha", each with one runway (write it with `WED_AptExport` or as text).
  - The dialog is modal, sorted by name, Import is disabled.
  - Sort by ID, click `XCCC`, Ctrl-click `XAAA`, Import. The world's new airports are `XAAA`, `XCCC` **in this order**, both are selected, and `XBBB` isn't there.
  - `GetMapVisibleBounds()` is the same after another `ZoomShowSel()`.
  - One `Undo` removes both. The dialog is gone.
  - Again: Esc changes nothing and leaves nothing to undo. Again: double-click on a row imports it.
  - Add the row "apt import" to `gatewayAndValidateWindowsClose` and `dialogEndsWithItsDocument`.
- [ ] **Step 2: Run** `searchTable` and `aptImport`. Expected: the build fails without the class.
- [ ] **Step 3: `WED_SearchTable`.** Search field with placeholder and clear button as in `WED_LibraryPanel.qt.cpp`. `QTreeView` on a `QStandardItemModel`: no root decoration, uniform row heights, alternating colours, `ExtendedSelection`, sorting by header, last column stretches, not editable. A proxy with
  - `filterAcceptsRow`: `tokenize_string_func` and `filter_match` from `STLUtils.h` on each searchable column. A row matches if **any** word is in it, as before and as in the library.
  - `lessThan`: empty cells last in both directions, text without case, else `QSortFilterProxyModel::lessThan`.
  - `beginFilterChange` and `endFilterChange(Direction::Rows)` when the text changes.

  A search drops the selection of the rows it hides. That is Qt's default and wanted. `SetRows` takes the model away from the proxy, fills it and puts it back; then one `resizeColumnToContents` per column, at most 40 average characters. A cell shows its text `simplified()` and has all of it as its tip, escaped, in `<p style='white-space:pre-wrap'>`. "count" reads "2 of 41358 selected".
- [ ] **Step 4: The import dialog.** "Import apt.dat", a size of about 100 average characters by 30 lines, columns Airport ID and Airport Name, `QDialogButtonBox` with Import (default) and Cancel. The search field has the focus. The old `DoIt` keeps its logic and order. The view's `activated` is Import. `WED_ShowAptImport` deletes an open one first, then uses `WED_ShowDialog`; `setModal(true)`.
  - `WED_AptImport` shows its alert about problems inside the open command, for all its callers. That is old: one entry in the bug list, no change here.
- [ ] **Step 5: Run** both tests, `gatewayAndValidateWindowsClose` and `dialogEndsWithItsDocument` on `wayland` and `x11`. Expected: all pass. Take pictures of the dialog, light at 100 % and dark at 200 %, and look at them.
- [ ] **Step 6: Commit** `apt.dat import: a Qt dialog with a list that sorts and searches`.

---

### Task 4: Validation list

**Files:**
- Create: `src/WEDCore/WED_ValidateList.qt.cpp`
- Modify: `src/WEDCore/WED_ValidateList.h`, `WED_Validate.{h,cpp}` (`WED_ValidateApt`), callers in `WED_AptIE.cpp`, `WED_SceneryPackExport.cpp`, `src/WEDMCP/WED_MCPToolsExport.cpp`, `cmake/WED.cmake`, `src/WEDResources/WED.rc`
- Delete: `src/WEDCore/WED_ValidateList.cpp`, `src/WEDResources/exclaim.png`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_DocDialog(parent, doc)`; `WED_SearchTable` with `SetRows`, `Rows`, `List`, `Selected`, `changed(bool by_search)`; `WED_ShowDialog`; in the tests `ShownDialog()`, `Search`, `Row`, `Click`.
- Produces:

```cpp
// WED_ValidateList.h, no Qt headers
void	WED_ShowValidateList(WED_Document * doc, WED_MapPane * map, const validation_error_vector& msgs, validation_purpose_t why);
void	WED_CloseValidateList(void);

// WED_Validate.h: `why` replaces abortMsg. No bool: a forgotten caller with a text would still compile, and mean true.
enum validation_purpose_t { validate_only, validate_for_export };
validation_result_t	WED_ValidateApt(WED_Document * resolver, WED_MapPane * pane, WED_Thing * root = NULL, bool skipErrorDialog = false,
							validation_purpose_t why = validate_only, validation_error_vector * out_msgs = NULL);
```

- [ ] **Step 1: Write the failing tests.** They call `WED_ShowValidateList` with messages made in the test: a warning about "Taxi" (with the airport), an error about two objects, a warning without an airport. Use codes on both sides of `warnings_start_here`.
  - `validateRowSelectsAndZooms`: the error is the first row. The dialog isn't modal. A click on the error selects exactly its two objects, with one undo step "Select Invalid". "Zoom to Issue" is enabled only now. After it, `GetMapVisibleBounds()` equals the bounds after `map->ZoomShowSel(1.05)`; after one "Zoom Out" those after `ZoomShowSel(1.05 * 1.4)`, after a second those after `ZoomShowSel(1.05 * 1.4 * 1.4)`. "Zoom to Issue" starts at 1.05 again. A double-click zooms like the button.
    - Select something else in the document, press "Zoom to Issue" with the row still chosen: the row's objects are selected again. Once more: no new undo step.
    - Ctrl-click on a second row selects the objects of both. A search that hides a selected row leaves the document's selection and the undo list alone.
    - With the list active, `doc.w->MenuQuery(gui_Undo, ...)` gives `!APL`: only the Mac refuses the document's commands under a dialog.
  - `validateRowAfterEdits`: delete one of the two objects with the list open, click the row: the other is selected. Delete that one too: the click leaves the selection as it was, and nothing is added to the undo list. Undo both deletions, click: both are selected.
  - `validateClickKeepsTypedText`: type into a cell of the property table as `mousePanelEndsEachEdit` does, don't press Return, click a row of the list: the new name is in the document. Without Step 4 it is lost, as a change of the selection discards an open edit. Once more after a second document was the active window in between.
  - `validateAgain`: a second Validate replaces the list. A Validate without problems closes it and shows the alert as before.
  - `validateOnExport`: with a warning, `WED_DoExportPack` returns true, and the line above the list has "don't stop the export"; with an error it returns false, and the line has "Nothing was exported". With `skipErrorDialog` there is no list.
- [ ] **Step 2: Run** them. Expected: the build fails.
- [ ] **Step 3: Write the dialog.** "Validation Results", modeless, a line "summary" at the top, the table with Kind, Airport, Problem (all three searchable), buttons "Zoom to Issue", "Zoom Out" and Close.
  - "summary": `validate_only`: "2 errors, 3 warnings". `validate_for_export` with errors: "Nothing was exported: fix the errors first."; with warnings only: "These are only warnings. They don't stop the export.". There is no "Waive warnings & proceed" any more: it did nothing, as the export had already run.
  - Kind is "Error" or "Warning" with `QStyle::SP_MessageBoxCritical` or `SP_MessageBoxWarning` as its icon. The rows go in with errors first, else in the order of `msgs`, and the view starts unsorted (`sortByColumn(-1, Qt::AscendingOrder)`). Airport is the ID, or "Off Airport".
  - Keep for each row the IDs of `bad_objects`; the pointers are used only in the constructor.
  - Always make a new one, with `WED_ShowDialog`. Its parent is the window that the user is in, normally the document's. It ends with its document in any case.
- [ ] **Step 4: Selecting,** one function for `changed(false)`, "Zoom to Issue" and the double-click:
  - First save text that is being typed, as `GUI_QtFocus` does it. `EndOpenEdits` saves only in the application's focus chain, and that can be in another document's window. So go up from `map` with `GetCmdParent()` to the document's `GUI_Window` and call its `FocusChain(1)`; that leaves the focus inside the window alone. Without a map skip this. Then `GUI_TextTable::EndOpenEdits()`. It can show an alert: hold a `QPointer` to the dialog and stop if it is gone.
  - Collect what `mDoc->GetArchive()->Fetch(id)` still gives for the chosen rows. Nothing: do nothing. The same as the selection now: no command. Else the command "Select Invalid" as in the old `ReceiveMessage`.
  - The zoom comes after it. "Zoom Out" only multiplies by 1.4 and zooms. `map` can be null: then there are no zoom buttons.
- [ ] **Step 5: `WED_ValidateApt`:** `WED_CloseValidateList()` at the start, unless `skipErrorDialog`. The two exports pass `validate_for_export`.
- [ ] **Step 6: `EveryShortcut`** in the tests presses Ctrl+Shift+V and then expects the document's window in front. Its `CloseExtraWindows` closes only `XWin`s: let it close visible `QDialog`s too.
- [ ] **Step 7: Run** the tests, `everyShortcutWithEmptySelection`, `everyShortcutWithWrongSelection`, `gatewayAndValidateWindowsClose` and the MCP phases 1 to 3 (`test/qt/headless.sh wayland python3 test/mcp/test_phase1.py build_Release/WED`). Expected: all pass, `0 failure(s)`. By hand: click between list and map, undo in the map and from the menu with the list in front, edit a property with the list open.
- [ ] **Step 8: Commit** `Validation results: a Qt list that stays open while you fix things`. In the same commit remove from the bug list "Validation results dialog doesn't gate export" and "Pack export validation dialog lost its Cancel Export label", and correct `docs/knowledge/wed-validation.md` ("The results dialog does not gate anything" and what it says about `WED_AptTable`).

---

### Task 5: Gateway import without a window

**Files:**
- Modify: `src/WEDImportExport/WED_GatewayImport.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`, `test/qt/FakeGateway.h`

**Interfaces (produced),** in `WED_GatewayImport.h`; no windows, no downloads, no Qt:

```cpp
struct GatewayAirport {
	string	icao, name, codes;			// codes: ICAO, FAA and local, without repeats
	string	date, artist;				// locked until and by whom; for moderators: accepted when and from whom, filled in by the dialog
	int		scenery_id;					// what to import if several airports are chosen, 0 = none
	bool	has_accepted;				// a version waits for approval
};
struct GatewayVersion {
	int		scenery_id, parent_id;
	string	user, status, uploaded, artist_comments, moderator_comments;		// uploaded: "2021-11-25 05:19"
	string	accepted;					// the date, empty if it never was
};
struct GatewayPack { string icao; int scenery_id; vector<char> zip; };

// They return false with a text for the user.
bool	WED_ReadGatewayAirports(const string& json, vector<GatewayAirport>& out, string& error);
bool	WED_ReadGatewayVersions(const string& json, vector<GatewayVersion>& out, string& error);
bool	WED_ReadGatewayPack(const string& json, GatewayPack& out, string& error);
bool	WED_ImportGatewayPacks(WED_Document * doc, WED_MapPane * map, WED_PropertyPane * props, const vector<GatewayPack>& packs,
				bool drop_xp11_zones, string& error);		// one command, or nothing changed. props can be null.
```

The old dialog keeps its own code until Task 6 deletes it.

- [ ] **Step 1: Special airports in the fake Gateway.** A pack is `{"scenery": {"sceneryId": n, "icao": "...", "masterZipBlob": base64}}`. Its zip is made in the test with `FILE_compress_dir`: `<code>.dat` with one airport, `<code>.txt` in DSF2Text's format with one object and one exclusion zone (as `DSFTool --dsf2text` writes them). Versions are `{"airport": {"icao", "recommendedSceneryId", "scenery": [{"sceneryId", "parentId", "userName", "dateUploaded", "dateAccepted", "dateApproved", "artistComments", "moderatorComments", "Status"}]}}`; dates like `2021-11-25T05:19:49.000Z`, many fields null.

| Code | In the list | Versions, pack |
|---|---|---|
| `XGWA` | recommended 95001, `checkedOutBy` and `checkOutEndDate` 2030-01-01 | 95001 recommended, 95000 declined but accepted before, 94999 only uploaded; comments with a line break and `<b>` |
| `XGWB` | recommended 88001 | pack from the time of X-Plane 11, `flatten` set |
| `XGWC` | recommended 95100, one more accepted than approved | 95101 "Accepted", 95100 approved |
| `XGWN` | null as recommended | none |
| `XGWE` | recommended 95500 | 500 for the pack |
| `XGWZ` | recommended 95600 | a pack whose `.dat` is valid (header and `99`) but has no airport |
| `XGWK` | recommended 95650 | a pack whose `.dat` is no apt.dat |
| `XGWJ` | recommended 95700 | the pack is no JSON |
| `XGWH`, `XGWI` | recommended 95800, 95900 | as `XGWA`; for tests with `hold`. One airport per test: afterwards it is in the cache, and `hold` does nothing |

- [ ] **Step 2: Write the failing tests.**
  - `gatewayAnswers`: the three readers with the fake answers (as files or strings): counts, `codes`, `scenery_id` 0 for null and for a deprecated airport, `uploaded` from `dateUploaded`, 94999 left out. For each: empty text, `[]`, `{}`, `null` and a wrong type of a member give false and a text, and no exception.
  - `gatewayPackImport`, packs `XGWA` and `XGWB`, once with `drop_xp11_zones` and once without: both airports in this order, scenery IDs, objects; city "Alphaville" for `XGWA`; with it `XGWB` has no exclusion zone and no `flatten`, `XGWA` keeps its zone; without it all stays. The last airport is selected and current, `gExportTarget` is `wet_gateway` (put it back). One `Undo` removes both.
  - `gatewayPackImportFails`: `XGWA` with `XGWZ`; with `XGWK`; with a zip that is no zip; with a zip that has `../evil.txt`, `a/b.txt` or `a\b.txt`; with the `icao` `../X`. False with a text, no new airport, nothing to undo, no file outside the package's folder. For `XGWK` one alert is expected, see below; for the others none.
- [ ] **Step 3: Run** them. Expected: the build fails.
- [ ] **Step 4: Write the functions** from `FillICAOFromJSON`, `FillVersionsFromJSON`, `ImportSpecificVersion`, `MemFileHandling` and the end of `TimerFired`, without changing what they do to the document. The order of creating objects stays, and the exclusion zones and `flatten` go after each airport, as now, if `drop_xp11_zones` and its ID is below 94010. Differences:
  - JSON that is no object, or without the expected member, is an error, also where JsonCpp would throw. An empty blob is an error; `&*outString.begin()` of an empty vector goes.
  - The names in a zip come from the server. One with `/`, `\` or `:` is refused before any file of the zip is written. The same for `icao`, or if that is empty, before the zip itself is written. Real packs have none of these. Text: "The pack of <ID> has a file with a bad name.".
  - `g->CountChildren()` without an airport crashed. Now: "The pack of <ID> has no airport.".
  - Each error aborts the command. When the temporary files are deleted stays as it is: `GATEWAY_IMPORT_FEATURES` is 1 in `XDefs.h`, so `<ID>.zip`, `.dat` and `.txt` stay in the package, as its comment says.
  - `WED_ImportOneAptFile` shows an alert for a `.dat` that can't be read (`XGWK`; a valid one without airports passes silently), inside the open command. This is an exception from "no alert in a command": old, and used elsewhere. The test expects it in `sAlerts`.
- [ ] **Step 5: Run** the tests. Expected: all pass.
- [ ] **Step 6: Commit** `Gateway import: reading and importing work without the window`. The crash that is in the bug list is still there in the old dialog; Task 6 removes the entry.

---

### Task 6: Gateway import dialog

**Files:**
- Create: `src/WEDImportExport/WED_GatewayImportDialog.qt.cpp`
- Modify: `src/WEDImportExport/WED_GatewayImport.{h,cpp}` (the old dialog goes; `WED_DoImportFromGateway` keeps its parameters), `cmake/WED.cmake`
- Delete: `src/WEDImportExport/WED_AptTable.{h,cpp}`, `WED_VerTable.{h,cpp}`, `WED_ICAOTable.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: the functions and structs of Task 5 in `WED_GatewayImport.h`; `WED_Download` with `Start(request, what, done)`, `ShowText(text)`, `failed`; `WED_MetadataCSVRequest()`; `WED_SearchTable`; `WED_DocDialog`; `WED_ShowDialog`. Look at their headers. In the tests `ShownDialog()`, `Search`, `Row`, `Click`, `sConfirmAnswer`, `sConfirms`, `sConfirmInCommand`, `sAlerts`, and the list for `kHooks.get_multi_file_path`.
- Produces: nothing for later tasks.

- [ ] **Step 1: Write the failing tests** (the airports are in `FakeGateway.h`).
  - `gatewayImportOne`: the airports page appears with more than 41000 rows; "Next" is disabled. Search `xgwa`, click, "Next". The versions page has two rows, 95001 first and "Recommended"; the comment is on one line, its tip has `&lt;b&gt;`. "Back" shows the airports with the search as it was. Next again, select 95001, "Import": the airport `XGWA` is there and selected, with ID 95001; no question was asked; the dialog is gone. One `Undo` removes it.
  - `gatewayImportSeveral`: sort by name backwards, choose `XGWB`, `XGWA` and `XGWN` with Ctrl. The button reads "Import Recommended". One question (`sConfirms`), asked while **no command is open** (`sConfirmInCommand`). With `sConfirmAnswer` 1 both airports are there in the list's order, and `XGWB` has no zone; with 0 both have theirs.
  - `gatewayImportFails`, rows `XGWE`, `XGWZ`, `XGWK`, `XGWJ`, each together with `XGWA`: the dialog stays with a text, no new airport, nothing to undo. "Back" returns to the airports.
  - `gatewayImportCancel`: `hold`, choose `XGWH`, "Next", Esc: the dialog goes. Release: nothing happens, no alert.
  - `gatewayImportWithFile`: the picker gives a file with ` xgwa`, `XGWB`, `NOPE` in lines. Only upper case counts, as before, so only `XGWB` is selected, also with an active search. A cancelled picker changes nothing.
  - `gatewayImportModerator`: with `gModeratorMode` the row of `XGWC` has date and artist of 95101, sorted by date, and 95101 is what "Import Accepted" would take.
  - `dialogEndsWithItsDocument`, row "gateway import": the document closes while the versions of `XGWI` are on `hold`. Then release.
- [ ] **Step 2: Run** them. Expected: they fail, as `ShownDialog()` is null.
- [ ] **Step 3: The dialog.** "Import from Gateway", `setModal(true)`, about 120 average characters by 35 lines. A `QStackedWidget` with the pages "download" (`WED_Download`), "airports", "versions"; one `QDialogButtonBox`.
  - Steps are functions that end by starting the next download: CSV, list, airports page; versions, versions page; packs, import. There is no phase number. Each page sets which buttons are visible.
  - Buttons: Cancel; Back on the versions page, and after a failure if the list was read; "Select with File..." on the airports page; the default button "Next", from two airports on "Import Recommended" ("Import Accepted" for moderators), on the versions page "Import". The selection enables it. `activated` does the same.
  - After `failed` the download counts down and tries again by itself. If it then succeeds, the dialog simply goes on. For an answer that can't be read use `ShowText`: that doesn't try again.
  - Addresses, domains and folder prefixes as in the old `StartICAODownload`, `StartVersionsDownload` and `NextVersionsDownload`. So files that are in the cache are found.
  - Airports: Airport ID, Airport Name, ICAO/FAA/Local, then "Locked until" and "by Artist", or "Date Accepted" and "User Name". The first three are searchable. Sorted by name; for moderators by date.
  - Versions: Scenery ID, Parent ID, User Name, Status, Date Uploaded, Artist Comments, Moderator Comments; all searchable, several can be chosen. Sorted by scenery ID, highest first. (The old table had the newest accepted date first.)
  - Several airports: rows ascending, as the old `set<int>` did. Those with ID 0 are left out; if none is left, `DoUserAlert("None of these airports has scenery to import.")` and stay. The limit is 300, for `GATEWAY_IMPORT_MODE` 50000; the alert names the real number.
  - Moderators: after the list, one download of `/airport/<code>` for each airport with `has_accepted` (184 today), with "12 of 184" in the text, before the page appears. One that fails is "Unknown" and is skipped, not waited for. It replaces the loop with `sleep_for`.
  - Text for packs: "Pack 3 of 12: <ID>".
  - Before the slow parts (reading the list takes half a second, importing longer) set the text and call `repaint()`, then go on. If that doesn't reach the screen on Wayland, start the work from a `QTimer::singleShot` of 50 ms with the dialog as context, and only if the dialog is still visible.
  - The question, once, if any pack has an ID below 94010, with the old words and buttons, before `WED_ImportGatewayPacks`.
  - Success closes the dialog.
- [ ] **Step 4: Run** the tests and `gatewayAndValidateWindowsClose` on both modes. Expected: all pass.
- [ ] **Step 5: Compare with the old WED, with real packs.** Both WEDs get `--gateway_api_url=http://127.0.0.1:<port>/`. The old one has no guard, so this is what keeps it away from the real Gateway.
  - The server: `python3 W/run-plan6/gwserver.py W/run-plan6/gw <port>`. It knows only GET and hands out real answers: the list, LOWI, KSEA (versions only), SSXN, and the packs 88034 (LOWI) and 105672 (SSXN). For another airport read its two files once with a plain GET (`curl -A Mozilla/5.0`) into that folder.
  - Each WED with `--mcp`, its own `--prefs`, `--xsystem` and `XDG_CACHE_HOME`. The old one doesn't know `--cache`. Put the real `csv` and `cifp` of that folder into both caches as `airport_metadata.csv` and `runway_coordinates.txt`, with their `.cache_object_info` (see `FakeGateway::SeedCache`).
  - Open the dialog with `execute_command wed_ImportGateway`, choose with real mouse events (`W/shots/tools`), then `dump_document`.
  - LOWI, version 88034, with the question answered "Delete as recommended" (`set_dialog_answers`); the same with "Keep all". LOWI and SSXN together.
  - Expected: `diff` of the dumps is empty, apart from the package's name. If there is another difference, find its cause; don't explain it away.
- [ ] **Step 6: Commit** `Gateway import: a Qt dialog; errors are shown, and one question for all airports`. In the same commit remove "Gateway import crashes when the downloaded apt.dat has no airport" from the bug list, take the moderators' loop out of "Main-thread blocking waits on network", and correct `docs/knowledge/wed-import-export.md`.

---

### Task 7: Two old bugs in the upload

**Files:**
- Modify: `src/WEDImportExport/WED_DSFExport.cpp` (`DSF_Export`), `src/Network/curl_http.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`, `test/qt/FakeGateway.h`

**Interfaces:**
- Consumes: `sGateway` (`FakeGateway`), `Doc`, `NewDoc()`, `FILL(doc)`.
- Produces: in the class `curl_http_get_file`:

```cpp
	static void		set_timeouts(int stall_seconds, int answer_seconds);		// 30 and 180 at first; for tests
```

- [ ] **Step 1: Write the failing tests.**
  - `gatewayExportKeepsOtherDSFs`, with `FILL(doc)`: write two files that don't belong to the shapes' tile, `Earth nav data/+40+000/+41+002.dsf` and `Earth nav data/+50+000/+51+000.dsf`, in the package, and list both in the document pref `export/last`, separated by a blank, without `Earth nav data/`. Then `WED_ExportPackToPath(apt, doc.d, <temporary folder>, problems)`, as the upload does. Both files and the pref are as before. **Run it before the fix: by reading, both files are lost and the pref is changed.** If the test passes at once, the bug list is wrong: correct the entry and skip the fix.
    - The other half, so that the fix doesn't break it: the same call with the package's own folder (`LookupPath` of an empty string) still deletes both, as they are out of date. Not `WED_DoExportPack`: that validates first, and these shapes may have errors.
  - `uploadTimeouts`, with `curl_http_get_file` and its constructor for a PUT, to the fake server, `set_timeouts(2, 6)`: an answer after 4 seconds arrives; one after 10 gives `CURLE_OPERATION_TIMEDOUT`; a body of 8 MB that the server reads evenly in 5 seconds arrives (`httplib`'s `ContentReader`, sleeping between the pieces). The clock in there has steps of a second, so keep these distances. Before the fix the first and the third fail. Put the timeouts back.
- [ ] **Step 2: Run** them. `set_timeouts` alone comes first, so that the test builds with the old behaviour. Expected: they fail as described.
- [ ] **Step 3: The DSFs.** `DSF_export_info_t` remembers what the last export wrote (`export/last`), and deletes from the **document's** package what this one didn't write. In `DSF_Export` give it the resolver only if `package` is the document's own folder (`LookupPath` of an empty string), else null.
- [ ] **Step 4: The timeouts** in `progress_cb`. Count uploaded bytes like downloaded ones. When everything is handed over (`m_put` is empty, and it wasn't at the start), the longer limit counts. Initialise `m_errcode` and `m_last_dl_amount` in the constructor for PUT and POST.
- [ ] **Step 5: Run** the tests, and all MCP phases and parity: `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `test/qt/headless.sh wayland python3`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Expected: all pass, `0 failure(s)`, `0 difference(s)`.
- [ ] **Step 6: Commit,** two commits: `Gateway export keeps the exported DSFs of the package`, `Gateway upload: no timeout while it makes progress`. In them remove from the bug list "Gateway upload may delete the user's exported DSFs" and "Upload stall timeout ignores upload progress", and correct their articles (`wed-import-export.md`, `wed-network-and-filecache.md`).

---

### Task 8: Gateway export without a window

**Files:**
- Modify: `src/WEDImportExport/WED_GatewayExport.{h,cpp}`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `WED_SendToGateway(request, answer, error)`, `WED_UploadRefusal(args)` (Task 1); in the tests `sConfirmAnswer` (what questions are answered), `sConfirms`, `sConfirmInCommand`, `sAlerts`.
- Produces:

```cpp
// WED_GatewayExport.h, no window, no Qt
struct GatewayUpload {
	string		user, password, comment;		// in
	string		request;						// out: the JSON
	set<int>	problem_ids;					// out: objects that could not be exported
};
enum GatewayUploadResult { upload_ready, upload_cancelled, upload_failed };		// cancelled: the user has seen why
GatewayUploadResult	WED_MakeGatewayUpload(WED_Document * doc, WED_Airport * apt, const string& csv_path, GatewayUpload& io, string& error);
int		WED_ReadUploadAnswer(const vector<char>& answer, string& error);		// the new scenery ID, or -1
string	WED_UploadErrorText(curl_http_get_file& curl);							// with the warning below, if it is needed
```

- [ ] **Step 1: The airport for the tests.** `GatewayReady(doc)`: the runway of `test/mcp/fixture_runway_taxiroute.json` (09/27, 42.0 north, 71.01 to 70.99 west) and round it a `WED_AirportBoundary` of four straight nodes, a ring 200 m away, counter-clockwise, made with `WED_MCP_InjectObjects` like the shapes in `Fill`; an object inside, so that there is a DSF. Name "Test Airport", ID `XTST`, scenery ID 7. No tower. That name gives a warning in any case; without the boundary there is an error (`err_airport_no_boundary`). By reading it has no **error** for the Gateway, but nobody has run it, and nothing in the repository is known to be clean. So check this first with the MCP tool `validate` and `target="gateway"`, and correct what it reports.
- [ ] **Step 2: Write the failing tests.** Every test that can send begins with `QCOMPARE(WED_get_GW_api_url(), sGateway->Url());`.
  - `gatewayUploadRequest`: with a warning and `sConfirmAnswer` 1. The JSON has in `scenery`: `icao` `XTST`, `parentId` "7", `userId`, `password`, `artistComments` with its line break and "é", `type`, `clientVersion`, `additionalMetadata.city` "Testville", and a `masterZipBlob` that is a zip with `XTST.dat` and `XTST_Scenery_Pack.zip`. `gExportTarget` is as before, no `temp*` folder and no zip is left. The password isn't in the log. One `Undo` removes the city.
  - `gatewayUploadStops`: a warning and 0: `upload_cancelled`. An error: `upload_cancelled` with the alert, and the target stays on Gateway, as before. The question comes with no command open.
  - `gatewayUploadAnswers`: `{"sceneryId": 9}` gives 9. Empty, no JSON, `[]` and without `sceneryId` give -1, and a text with "may have arrived".
- [ ] **Step 3: Run** them. Expected: the build fails.
- [ ] **Step 4: `WED_MakeGatewayUpload`,** from the old `Submit`, same order and same files; `Submit` calls it and the other two. Differences:
  - `WED_UploadRefusal` first, before the document changes: `upload_failed` with its text.
  - `StateChanged()` before `fill_in_airport_metadata_defaults`, so the step can be undone. As before it is a step of its own: the upload is over only later.
  - `problem_children` become IDs at the end.
  - A failed `mkdtemp`, and a failed `FILE_compress_dir` instead of its `Assert`: `upload_failed` with a text, the folder removed, the target put back.
  - The target stays on Gateway after a cancelled one, and is put back otherwise, as now.
  - `LOG_MSG` of the request stays before the password goes in. `SPLAT_CURL_IO` and `KEEP_UPLOAD_MASTER_ZIP` stay; `BULK_SPLAT_IO` with `Iterate_JSON_One_Airport` goes, as it needs the old window.
- [ ] **Step 5: `WED_UploadErrorText`:** the words of `InterpretNetworkError`. Unless it is certain that nothing arrived, add: "The airport may have arrived all the same. Look at the Gateway before you upload it again, or it is there twice." It is certain for: couldn't resolve proxy or host, couldn't connect, SSL errors at the start (`CURLE_SSL_CONNECT_ERROR`, `CURLE_PEER_FAILED_VERIFICATION`), and answers 400 to 499. The texts of `WED_ReadUploadAnswer` get it too.
- [ ] **Step 6: Run** the tests, and all MCP phases and parity: `test_parity.py build_Release/WED --out <dir> --dsftool build_Release/DSFTool` in `test/qt/headless.sh wayland python3`, then `test/mcp/compare_parity.py W/ref2 <dir>`. Expected: all pass, `0 failure(s)`, `0 difference(s)`.
- [ ] **Step 7: Commit** `Gateway export: packing and reading the answer work without the window`.

---

### Task 9: Gateway export dialog

**Files:**
- Create: `src/WEDImportExport/WED_GatewayExportDialog.qt.cpp`
- Modify: `src/WEDImportExport/WED_GatewayExport.{h,cpp}` (the old dialog goes; `WED_DoExportToGateway` stays), `src/GUI/GUI_Button.{h,cpp}`, `GUI_TextField.{h,cpp}`, `GUI_FilterBar.{h,cpp}`, `cmake/WED.cmake`, `src/WEDResources/WED.rc`
- Delete: `src/GUI/GUI_FormWindow.{h,cpp}`, `src/GUI/GUI_Label.{h,cpp}`, `src/WEDResources/push_buttons.png`
- Test: `test/qt/WEDQtTest.cpp`

**Interfaces:**
- Consumes: `GatewayUpload`, `WED_MakeGatewayUpload`, `WED_ReadUploadAnswer`, `WED_UploadErrorText`, `WED_SendToGateway` (`WED_GatewayExport.h`); `WED_Download`, `WED_MetadataCSVRequest`; `WED_DocDialog`; `WED_ShowDialog`; in the tests `GatewayReady(doc)` (Task 8), `ShownDialog()`, `sConfirmAnswer`.
- Produces: nothing for later tasks.

- [ ] **Step 1: Write the failing tests.** A helper opens the dialog for all of them. It begins with `if (WED_get_GW_api_url() != sGateway->Url()) qFatal("not the fake Gateway");`, before any key or click.
  - `gatewayExport`: `GatewayReady`, `sConfirmAnswer` 1.
    - "upload" is disabled until the CSV is there, and without a user name or password. The password field has `QLineEdit::Password`. Return in the empty user field sends nothing.
    - Type `tester`, `not-a-password` and a comment. Set `hold`, press. Esc, the close box and a second click on the place of the button change nothing. Release. `Uploads().size()` is 1.
    - The dialog says that it was uploaded. The airport has ID 4711. One `Undo`: ID 7. The password isn't in the log, the prefs or `earth.wed.xml`.
    - Open again: user name, password and comment are still there. They live only until WED ends, as before.
  - `gatewayExportFails`: 401 with the text "bad password": that text, without "may have arrived"; 500 and 200 with an empty body: with it. The ID stays 7. "Back" returns to the form with everything typed.
  - `gatewayExportStops`: `sConfirmAnswer` 0: no upload, the form is still there.
  - `gatewayExportAirportGone`: undo the creation of the airport with the dialog open, press: a text, no upload.
  - `gatewayExportOtherDocument`: during an upload on `hold`, open a second document, try to make its window the active one (the window system may refuse, as the dialog is modal) and call `WED_DoExportToGateway` for it: the same first dialog is there, visible and still uploading. Release: the first airport gets its ID.
  - `dialogEndsWithItsDocument`, two rows: "gateway export", closed before the event loop runs, while the question for the CSV waits; "gateway upload", closed with the upload on `hold`.
- [ ] **Step 2: Run** them. Expected: they fail, as `ShownDialog()` is null.
- [ ] **Step 3: The dialog.** "Submit to the Airport Scenery Gateway", `setModal(true)`, a `QStackedWidget`.
  - Form page: airport ID and name as a label, then a `QFormLayout` with User Name, Password, Comments (`QPlainTextEdit`), below a `WED_Download` for the CSV that ends with "Airport metadata is ready.". Buttons "Learn More" (`WED_URL_UPLOAD_OK` with `GUI_LaunchURL`), "Upload" (default, name "upload"), Cancel. If the CSV fails, the download counts down and tries again by itself; Upload stays disabled.
  - Result page: a label (`Qt::PlainText`) and a busy bar. While it uploads: "Uploading the airport. This can take a few minutes.", no buttons. Afterwards "Learn More" and Close, or the error with Back and Close.
  - Upload: `WED_MakeGatewayUpload`; `upload_cancelled` leaves the form as it is; `upload_failed` shows its text; else `WED_SendToGateway`.
  - The form keeps the airport's ID (`GetID()`), and `Fetch`es it before the upload and after the answer. If it is gone after a success, the text gives the new scenery ID. The command for the new ID keeps its name "Successful submition to gateway.".
  - `vector<char> mResponse` before `unique_ptr<curl_http_get_file> mCurl`, so that the transfer ends first; a `QTimer` asks `is_done()` every 200 ms.
  - `reject()` does nothing while `mCurl` is there. That covers Esc and the close box.
  - Problem objects: the old alert, then the command "Select broken items." with what `Fetch` still gives.
  - The function that shows it: if one is open and visible, `raise()` and `activateWindow()`, and return. **Only then** `WED_ShowDialog`, which would delete a dialog with another parent, together with its upload.
- [ ] **Step 4: Remove** what has no user any more. Search `src`, `test`, `cmake` and `scripts` for each name first; part 5 must be complete, as the old Preferences used some.
  - `GUI_FormWindow`, `GUI_Label`, `btn_Push` in `GUI_Button`, `GUI_TextField::SetPasswordChar`, `GUI_FilterBar::ClearFilter`, `push_buttons.png` with its lines in `WED.rc` and `WED.cmake`.
  - In the tests `TestForm`, the row "form" and `copyPasteInModalDialog`: they test `GUI_FormWindow`.
- [ ] **Step 5: Run** the new tests, then all of `WEDQtTest` on both modes and the MCP phases 1 to 3. Expected: 0 failed, `0 failure(s)`.
- [ ] **Step 6: Commit** `Gateway export: a Qt form; the upload can't be closed by accident`. In the same commit, in the bug list: remove the entries about the failed CSV and `cache_status_cooling`; correct "Airport metadata edits bypass undo" (the export is fixed, `AddMetaDataKey` itself isn't).

---

### Task 10: Checks by hand, and the documents

**Files:**
- Modify: `docs/knowledge/` `wed-validation.md`, `wed-import-export.md`, `wed-network-and-filecache.md`, `gui-framework.md`, `wed-ui-panes.md`, `wed-mcp.md`, `wed-core-services.md`, `wed-design-principles.md`, `index.md`, `log.md`; `docs/superpowers/qt-widgets/decisions.md`, `slice-report.md`; `docs/superpowers/plans/2026-12-24-qt-widgets.md` (part 6 only); `src/WEDDocs/index.markdown`

- [ ] **Step 1: By hand on the virtual display,** with real mouse and key events (`W/run-plan7/lib7.py`, `sess.sh`) and pictures that you look at. Dark at 100 %, light at 150 %, dark at 200 % on Wayland; dark at 100 % on X11. Always with `--gateway_api_url=http://127.0.0.1:<port>/`; for reading `W/run-plan6/gwserver.py` serves the real list.
  - Each dialog: as small as it gets, maximised, on a screen of 1366 x 768. Tab through all fields. Nothing is cut off, and the icons for error and warning can be read.
  - The list of airports: the time until it appears, and whether "Reading the list of airports..." can be seen; one letter in the search; a click on each header. Note times that feel slow.
  - A full `apt.dat` of X-Plane, if one is at hand: import one airport of it.
  - A real scenery with many problems (`W/real-xp`): walk through the list with the arrow keys while the map follows with "Zoom to Issue"; fix one; validate again.
  - No network: stop the server, with an empty cache. Text and countdown in the Gateway import and the metadata update. Start it again: after at most a minute the import goes on by itself. Cancel during the countdown.
  - Export: a small Python server of your own on 127.0.0.1 that answers `PUT /scenery` with `{"sceneryId": 1}` after 10 seconds. Close box and Esc meanwhile; then quit WED during another one: WED ends, without a crash. Once without `--gateway_api_url` and with made-up fields: the refusal appears, and nothing is sent. Do this one **only if** `uploadOnlyToThisComputerInTests` passes, and with `https_proxy=http://127.0.0.1:1` set.

  Fix what is wrong, with a test. Put what is only different into the report.
- [ ] **Step 2: AddressSanitizer,** if a build is at hand (`slice-report.md` says what a copy needs): all tests of this part. Expected: no report. If there is none, say so in the report.
- [ ] **Step 3: Knowledge articles.** Search `docs/knowledge` for each name under "What goes" and for `xwin_style_modal`; correct each hit that is out of date. Add:
  - gui-framework.md: `WED_DocDialog`, why it deletes itself at once, modal with `show()`; `WED_SearchTable`; a dialog that changes the selection calls `EndOpenEdits` first.
  - wed-network-and-filecache.md: `WED_Download` and what it does with each status; `--cache`; the timeouts of an upload.
  - wed-import-export.md: which functions work without a window; the order of the Gateway import; what the upload does to the document; who may upload where.
  - wed-mcp.md: these dialogs are Qt now, still not answered; the list is modeless; a WED with `--mcp` can't upload to the real Gateway; how to test without it (`FakeGateway`, seeded cache).
  - index.md: the new files' places. log.md: one line per article.
- [ ] **Step 4: Decisions,** from the next free number, in the form Question, Options, Choice, Reason, Reverse: Choices 1 to 3, 6, 8 to 14, `--cache`, and the summary line in place of the "Cancel Export" label that the bug list wanted back.
- [ ] **Step 5: User manual** (`src/WEDDocs/index.markdown`): "Exporting the Scenery" (the list stays open, double-click zooms, warnings don't stop an export), the import from the Gateway and of apt.dat (search, several with Ctrl, what a search does to the selection), "Update Metadata", and the upload. List the pictures of old windows in the report.
- [ ] **Step 6: Report.** In `slice-report.md`: part 6 done, results of the test runs in its table's form, pictures of the validation list and the Gateway import in light and dark, "What users notice", the old switches that went, and the list below. In the main plan note at part 6 where the detailed plan is.
- [ ] **Step 7: Commit** `Docs: part 6, dialogs with tables and forms`.

**To check on Windows and on a Mac (goes into the report):**

1. All test programs and MCP scripts. `WED.rc` has two lines less: WED must link. The proxy variables must reach curl on Windows, or `nothingLeavesThisComputer` fails.
2. `--cache` keeps the user's own cache untouched on both.
3. Mac: the dialogs are windows, not sheets. The document's commands in the menu bar are grey while one of them or the validation list is active, Undo too; a click on the document brings them back. Cmd+C and Cmd+V work in the fields, Cmd+. and Esc cancel.
4. Mac: Return on a row of a list. Qt's `activated` may need Cmd+O or Cmd+Down there; the button must do it in any case.
5. Mac: Cmd+Q during an upload to a local server: WED ends.
6. Windows: Alt+F4 in each dialog closes only the dialog, and does nothing during an upload. With the validation list active, the menu of the document works.
7. Windows: the upload's folder is always called `tempXXXXXX` there (known, in the bug list). No old one is left, and nothing of it gets into the next zip.
8. Paths with letters outside ASCII: an import into a package with such a name.
9. The validation list stays in front of its document's window and doesn't cover a file picker or alert.
10. A comment in Japanese or with an emoji to a local server: the JSON has it as UTF-8.
11. Light and dark, also with a change while WED runs; 150 % and 200 %.
