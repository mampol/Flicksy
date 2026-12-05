#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <tchar.h>
#include <vector>
#include <algorithm>
#include <string>
#include "DpiAware.h"
#include "qrcodegen.hpp"
#include "TextEncoding.h"
#include "CSimpleHttpServer.h"
#include "CAppColorTheme.h"
#include "CPngResource.h"
#include "CFlicksyConfig.h"
#include "CMemoManager.h"
#include "CTrayIcon.h"
#include "CToggleSwitch.h"
#include "CPopupLayerWnd.h"
#include "CInputSender.h"
#include "ConfigDlg.h"
#include "CLogger.h"
#include "resource.h"
#include "Win32VisualStyle.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "version.lib")

#define APP_CLASS			_T("Flicksy")
#define CSIMPLEHTTPSERVER	_T("CSimpleHttpServer")
#define CAPPCOLORTHEME		_T("CAppColorTheme")
#define CFLICKSYCONFIG		_T("CFlicksyConfig")
#define CMEMOMANAGER		_T("CMemoManager")
#define CTRAYICON			_T("CTrayIcon")

//#define IDC_EDIT_PORT       1001
//#define IDC_SPIN_PORT		  1002
//#define IDC_EDIT_ROOT       1003
#define IDC_RADIO_SENDINPUT	1004
#define IDC_RADIO_CLIPBOARD	1005
#define IDC_CHECK_TOPMOST	1006
//#define IDC_CHECK_AUTOSTART	1007
//#define IDC_CHECK_STARTUP	1008
#define IDC_LIST_LOG		1009
#define IDC_SWITCH_THEME	1010

//std::filesystem::path gflicksytoml;
static Gdiplus::GdiplusStartupInput ggdiplusStartupInput;
static Gdiplus::Bitmap* gpBitmapBanner;
static Gdiplus::Bitmap* gpBitmapBannerDark;
//static HIMAGELIST ghImgListBtn, ghImgListBtnHover, ghImgListBtnPressed, ghImgListBtnGrayed, ghImgListBtnPin;
static Gdiplus::Bitmap* ghImgListBtn;
static Gdiplus::Bitmap* ghImgListBtnHover;
static Gdiplus::Bitmap* ghImgListBtnPressed;
static Gdiplus::Bitmap* ghImgListBtnGrayed;
static Gdiplus::Bitmap* ghImgListBtnPin;
static Gdiplus::Bitmap* gpBitmapConfig;
static ULONG_PTR ggdiplusToken = 0;
static HFONT ghFontBold, ghFont;
static HWND ghPopupQrWnd = nullptr;
//static int gnInputInterval = 5;

std::wstring gwstrVer;
std::string gstrLinkURL;
std::wstring gwstrShowURL;

struct QrBitmapCache
{
	HBITMAP hBitmap = nullptr;
	int width = 0;
	int height = 0;

	void Clear()
	{
		if (hBitmap)
		{
			DeleteObject(hBitmap);
			hBitmap = nullptr;
		}

		width = 0;
		height = 0;
	}
};
static QrBitmapCache gQRcache;
bool MakeQrBitmap(const std::string& text, int size, QrBitmapCache& cache);
/*
std::wstring Utf8ToWide(const std::string& src);
std::wstring SJisToWide(const std::string& s);
std::string WideToUtf8(const std::wstring& s);
std::string SjisToUtf8(const std::string& s);
*/
/*
void SendUnicodeChar(wchar_t ch);
void SendUnicodeText(const std::wstring& text);
void SendClipboardText(const std::wstring& text);
bool IsExtendedKey(WORD vk);
void SendKey(WORD vk);
*/
#define TIMER_ALTACT			1001
#define TIMER_ALT_FAILSAFE		1009
#define HOTKEY_FIRST_DELAY		700
#define HOTKEY_REPEAT			300
#define HOTKEY_FAILSAFE_TIMEOUT 8000
CInputSender inputsender;
void ReleaseHotkey(HWND hWnd);

std::string GetLocalIPv4();
std::wstring GetVersionString(const wchar_t* key);

void DrawBackground(HWND hWnd, HDC hdc, RECT& rc, const CAppColorTheme& theme);
void DrawHeader(HWND hWnd, HDC hdc, RECT& rc, const CAppColorTheme& theme);
void DrawPanels(HWND hWnd, HDC hdc, const CAppColorTheme& theme);
void DrawPanel(HDC hdc, const CAppColorTheme& theme, int index, const RECT& rc);
void DrawServerPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme);
void DrawOptionPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme);
void DrawQrPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme);
void DrawLogPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme);
void DrawQrCodeBox(HDC hdc, const std::string& utf8, int x, int y, int size);
void DrawTextLine(HWND hWnd, HDC hdc, int x, int y, const std::wstring& strTextLine, const UINT format = DT_SINGLELINE | DT_END_ELLIPSIS);
void DrawTextLine(HWND hWnd, HDC hdc, RECT& rc, const std::wstring& strTextLine, UINT format);

#define BUTTONSUBCLASS			_T("OldButtonProc")
void EnterSubclassButton(HWND hButton);
void LeaveSubclassButton(HWND hButton);
LRESULT CALLBACK StartStopBtnProc(HWND hBtn, UINT uMsg, WPARAM wParam, LPARAM lParam);
/*
#define REG_STARTUP				_T("Software\\Microsoft\\Windows\\CurrentVersion\\Run")
#define REG_VALUE				_T("Flicksy")
bool SetRunAtStartup(bool enabled);
bool IsRunAtStartup();
*/
void DrawQrPopupContents(Gdiplus::Graphics& g, int width, int height, LPVOID lpAnim);

bool ExecuteAction(const ActionConfig& action);
bool EnableShutdownPrivilege();

static CLogger logger;
constexpr int MAX_LOG_COUNT = 1000;
/*
enum class LogType
{
	Info,
	Server,
	Input,
	Error
};
*/
typedef struct LogItem
{
	LogType type;
	SYSTEMTIME st;
	std::wstring text;
} LOGITEM, * LPLOGITEM;
void AddLog(HWND hWnd, const LogType type, const std::wstring& text);
COLORREF GetLogColor(LogType type);

static INT_PTR PreCreateWindow(HWND hWnd, LPTSTR lpsCmdLine, int nCmdShow);
static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnCreateWindow(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnPaint(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnDpiChanged(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnMeasureItem(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnDrawItem(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnDrawStartStopBtn(HWND hWnd, LPDRAWITEMSTRUCT lpdis);
static LRESULT OnDrawTopmost(HWND hWnd, LPDRAWITEMSTRUCT lpdis);
static LRESULT OnDrawConfig(HWND hWnd, LPDRAWITEMSTRUCT lpdis);
static LRESULT OnDrawListLogs(HWND hWnd, LPDRAWITEMSTRUCT lpdis);
static LRESULT OnCommand(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnCtlColor(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnTimer(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpPopMessage(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpPopKey(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpPopHotkey(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpState(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpPopAction(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnHttpPopMemo(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static bool CommitMemoReq(HWND hWnd, CMemoManager* pMemoManager, CFlicksyConfig* pConfig, MemoRequest&& request);
static LRESULT OnHttpLog(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnTrayIcon(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnClose(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
static LRESULT OnDestroy(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);

static void ApplyTheme(HWND hWnd);
/*
std::wstring Utf8ToWide(const std::string& src)
{
	if (src.empty()) return L"";

	int len = MultiByteToWideChar(
		CP_UTF8,
		0,
		src.c_str(),
		static_cast<int>(src.size()),
		nullptr,
		0
	);

	std::wstring dst(len, L'\0');

	MultiByteToWideChar(
		CP_UTF8,
		0,
		src.c_str(),
		static_cast<int>(src.size()),
		dst.data(),
		len
	);

	return dst;
}

std::wstring SJisToWide(const std::string& s)
{
	if (s.empty()) return L"";

	int len = MultiByteToWideChar(
		932,
		0,
		s.c_str(),
		(int)s.size(),
		nullptr,
		0);

	std::wstring dst(len, L'\0');

	MultiByteToWideChar(
		932,
		0,
		s.c_str(),
		(int)s.size(),
		dst.data(),
		len);

	return dst;
}

std::string WideToUtf8(const std::wstring& s)
{
	if (s.empty()) return "";

	const int required = WideCharToMultiByte(
		CP_UTF8, 0,
		s.c_str(), -1,
		nullptr, 0,
		nullptr, nullptr);

	if (required <= 0) return "";

	std::string utf8;
	utf8.resize(required);

	WideCharToMultiByte(
		CP_UTF8, 0,
		s.c_str(), -1,
		utf8.data(), required,
		nullptr, nullptr);

	if (!utf8.empty() && utf8.back() == '\0')
	{
		utf8.pop_back();
	}

	return utf8;
}

std::string SjisToUtf8(const std::string& s)
{
	std::wstring utf16 = SJisToWide(s);
	std::string utf8 = WideToUtf8(utf16);
	return utf8;
}
*/
/*
void SendUnicodeText(const std::wstring& text)
{
	for (wchar_t ch : text)
	{
		SendUnicodeChar(ch);
		if(gnInputInterval > 0) Sleep(gnInputInterval);
	}
}

void SendUnicodeChar(wchar_t ch)
{

	INPUT input[2] = {};

	// Key Down
	input[0].type = INPUT_KEYBOARD;
	input[0].ki.wVk = 0;
	input[0].ki.wScan = ch;
	input[0].ki.dwFlags = KEYEVENTF_UNICODE;

	// Key Up
	input[1].type = INPUT_KEYBOARD;
	input[1].ki.wVk = 0;
	input[1].ki.wScan = ch;
	input[1].ki.dwFlags =
		KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;

	SendInput(_countof(input), input, sizeof(INPUT));
}

void SendClipboardText(const std::wstring& text)
{
	if (text.empty()) return;

	if (!OpenClipboard(nullptr)) return;

	EmptyClipboard();

	const SIZE_T size = (text.length() + 1) * sizeof(wchar_t);
	HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);
	if (!hMem)
	{
		CloseClipboard();
		return;
	}
	void* pMem = GlobalLock(hMem);
	if (!pMem)
	{
		GlobalFree(hMem);
		CloseClipboard();
		return;
	}
	memcpy(pMem, text.c_str(), size);
	GlobalUnlock(hMem);

	if (!SetClipboardData(CF_UNICODETEXT, hMem))
	{
		GlobalFree(hMem);
		CloseClipboard();
		return;
	}
	CloseClipboard();

	// Ctrl + V
	INPUT input[4] = {};

	input[0].type = INPUT_KEYBOARD;
	input[0].ki.wVk = VK_CONTROL;

	input[1].type = INPUT_KEYBOARD;
	input[1].ki.wVk = 'V';

	input[2].type = INPUT_KEYBOARD;
	input[2].ki.wVk = 'V';
	input[2].ki.dwFlags = KEYEVENTF_KEYUP;

	input[3].type = INPUT_KEYBOARD;
	input[3].ki.wVk = VK_CONTROL;
	input[3].ki.dwFlags = KEYEVENTF_KEYUP;

	SendInput(_countof(input), input, sizeof(INPUT));
}

bool IsExtendedKey(WORD vk)
{
	switch (vk)
	{
	case VK_LEFT:
	case VK_RIGHT:
	case VK_UP:
	case VK_DOWN:

	case VK_HOME:
	case VK_END:
	case VK_PRIOR:      // Page Up
	case VK_NEXT:       // Page Down
	case VK_INSERT:
	case VK_DELETE:

	case VK_RCONTROL:
	case VK_RMENU:

	case VK_NUMLOCK:
	case VK_DIVIDE:

		return true;
	}

	return false;
}

void SendKey(WORD vk)
{
	WORD scan =
		static_cast<WORD>(
			MapVirtualKey(vk, MAPVK_VK_TO_VSC));

	DWORD flags =
		KEYEVENTF_SCANCODE;

	if (IsExtendedKey(vk))
	{
		flags |= KEYEVENTF_EXTENDEDKEY;
	}

	INPUT input[2] = {};

	// Key Down
	input[0].type = INPUT_KEYBOARD;
	input[0].ki.wVk = 0;
	input[0].ki.wScan = scan;
	input[0].ki.dwFlags = flags;

	// Key Up
	input[1].type = INPUT_KEYBOARD;
	input[1].ki.wVk = 0;
	input[1].ki.wScan = scan;
	input[1].ki.dwFlags = flags | KEYEVENTF_KEYUP;

	SendInput(_countof(input), input, sizeof(INPUT));
}
*/
void ReleaseHotkey(HWND hWnd)
{
	KillTimer(hWnd, TIMER_ALT_FAILSAFE);
	KillTimer(hWnd, TIMER_ALTACT);

	if (inputsender.IsAltActive()) {
		inputsender.SendHotkey({
			MAKESENDKEY(VK_MENU, KEYEVENTF_KEYUP)
			});
		inputsender.SetAltActive(false);
	}
}

std::string GetLocalIPv4()
{
	char hostname[256] = {};

	if (gethostname(hostname, sizeof(hostname)) == SOCKET_ERROR)
		return "";

	addrinfo hints{};
	hints.ai_family = AF_INET;      // IPv4
	hints.ai_socktype = SOCK_STREAM;

	addrinfo* result = nullptr;

	if (getaddrinfo(hostname, nullptr, &hints, &result) != 0)
		return "";

	std::string ip;

	for (addrinfo* p = result; p != nullptr; p = p->ai_next)
	{
		sockaddr_in* addr =
			reinterpret_cast<sockaddr_in*>(p->ai_addr);

		char buf[INET_ADDRSTRLEN] = {};

		if (inet_ntop(
			AF_INET,
			&addr->sin_addr,
			buf,
			sizeof(buf)))
		{
			std::string candidate = buf;

			if (candidate != "127.0.0.1")
			{
				ip = candidate;
				break;
			}
		}
	}

	freeaddrinfo(result);

	return ip;
}

std::wstring GetVersionString(const wchar_t* key)
{
	wchar_t path[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, path, _countof(path));

	DWORD handle = 0;
	DWORD size = GetFileVersionInfoSizeW(path, &handle);
	if (size == 0) return L"";

	std::vector<BYTE> data(size);

	if (!GetFileVersionInfoW(path, 0, size, data.data()))
	{
		return L"";
	}

	struct LANGANDCODEPAGE
	{
		WORD wLanguage;
		WORD wCodePage;
	};

	LANGANDCODEPAGE* translate = nullptr;
	UINT translateSize = 0;

	if (!VerQueryValueW(data.data(),
		L"\\VarFileInfo\\Translation",
		reinterpret_cast<LPVOID*>(&translate),
		&translateSize))
	{
		return L"";
	}

	if (translateSize < sizeof(LANGANDCODEPAGE)) return L"";

	wchar_t query[256] = {};

	swprintf_s(query, L"\\StringFileInfo\\%04x%04x\\%s", translate[0].wLanguage, translate[0].wCodePage, key);

	wchar_t* value = nullptr;
	UINT valueSize = 0;

	if (!VerQueryValueW(data.data(), query, reinterpret_cast<LPVOID*>(&value), &valueSize))
	{
		return L"";
	}

	return value ? value : L"";
}

void DrawBackground(HWND hWnd, HDC hdc, RECT& rc, const CAppColorTheme& theme)
{
	FillRect(hdc, &rc, theme.WindowBrush());

	SelectObject(hdc, ghFont);
	SetTextColor(hdc, (theme.Colors()).subText);
	SetBkColor(hdc, (theme.Colors()).windowBg);
	std::wstring wstr = _T("DarkMode");
	DrawTextLine(hWnd, hdc, 640, 509, wstr);
}

void DrawHeader(HWND hWnd, HDC hdc, RECT& rc, const CAppColorTheme& theme)
{
	HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, theme.HeaderBrush());
	HPEN hOldPen = (HPEN)SelectObject(hdc, theme.HeaderPen());
	RoundRect(hdc, 2, 1, DpiScale(hWnd, rc.right - 2), DpiScale(hWnd, 84), 4, 4);

	if (gpBitmapBanner && gpBitmapBannerDark)
	{
		Gdiplus::Graphics graphics(hdc);
		if (theme.Mode() == ColorMode::Dark) {
			graphics.DrawImage(gpBitmapBannerDark,
				DpiScale(hWnd, 16),
				DpiScale(hWnd, 6),
				DpiScale(hWnd, gpBitmapBannerDark->GetWidth()),
				DpiScale(hWnd, gpBitmapBannerDark->GetHeight()));
		}
		else {
			graphics.DrawImage(gpBitmapBanner,
				DpiScale(hWnd, 16),
				DpiScale(hWnd, 6),
				DpiScale(hWnd, gpBitmapBanner->GetWidth()),
				DpiScale(hWnd, gpBitmapBanner->GetHeight()));
		}
	}

	HFONT hOldFont = (HFONT)SelectObject(hdc, ghFont);
	COLORREF colOldBkColor = SetBkColor(hdc, (theme.Colors()).headerBg);
	COLORREF colOldText = SetTextColor(hdc, (theme.Colors()).subText);
	DrawTextLine(hWnd, hdc,
		700, 52,
		gwstrVer);
	SetBkColor(hdc, colOldBkColor);
	SetTextColor(hdc, colOldText);
	SelectObject(hdc, hOldFont);

	SelectObject(hdc, hOldBrush);
	SelectObject(hdc, hOldPen);
}

void DrawPanels(HWND hWnd, HDC hdc, const CAppColorTheme& theme)
{
	DrawPanel(hdc, theme, 0,
		{ DpiScale(hWnd, 16), DpiScale(hWnd, 96), DpiScale(hWnd, 255), DpiScale(hWnd, 296) });

	DrawPanel(hdc, theme, 1,
		{ DpiScale(hWnd, 271), DpiScale(hWnd, 96), DpiScale(hWnd, 510), DpiScale(hWnd, 296) });

	DrawPanel(hdc, theme, 2,
		{ DpiScale(hWnd, 526), DpiScale(hWnd, 96), DpiScale(hWnd, 764), DpiScale(hWnd, 296) });

	DrawPanel(hdc, theme, 3,
		{ DpiScale(hWnd, 16), DpiScale(hWnd, 310), DpiScale(hWnd, 764), DpiScale(hWnd, 502) });
}

void DrawPanel(HDC hdc, const CAppColorTheme& theme, int index, const RECT& rc)
{
	HGDIOBJ oldBrush = SelectObject(hdc, theme.PanelBrush(index));
	HGDIOBJ oldPen = SelectObject(hdc, theme.PanelPen(index));

	RoundRect(hdc,
		rc.left,
		rc.top,
		rc.right,
		rc.bottom,
		18,
		18);

	SelectObject(hdc, oldBrush);
	SelectObject(hdc, oldPen);
}

void DrawServerPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme)
{
	HFONT hOldFont = (HFONT)SelectObject(hdc, ghFontBold);
	COLORREF oldtextcolor = SetTextColor(hdc, (theme.Colors()).text);
	COLORREF oldbkcolor = SetBkColor(hdc, (theme.Colors()).panelBg[0]);
	std::wstring wstr = _T("Server");
	DrawTextLine(hWnd, hdc, 32, 102, wstr);

	std::wstring wstrState;
	COLORREF colState = theme.Colors().subText;
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (pServer) {
		switch (pServer->GetState())
		{
		case ServerState::Starting:
			wstrState = L"● Starting";
			colState = RGB(7, 207, 1);
			break;

		case ServerState::Running:
			wstrState = L"● Running";
			colState = RGB(7, 207, 1);
			break;
		case ServerState::Stopping:
			wstrState = L"■ Stopping";
			colState = RGB(220, 10, 10);
			break;

		case ServerState::Stopped:
			wstrState = L"■ Stopped";
			colState = RGB(220, 10, 10);
			break;

		case ServerState::Error:
			wstrState = L"▲ Error";
			colState = RGB(250, 1, 1);
			break;

		}
	}

	SetTextColor(hdc, (theme.Colors()).panelText[0]);
	SelectObject(hdc, ghFont);
	wstr = _T("STATUS");
	DrawTextLine(hWnd, hdc, 32, 138, wstr);
	wstr = _T("PORT");
	DrawTextLine(hWnd, hdc, 32, 167, wstr);
	wstr = _T("ROOT");
	DrawTextLine(hWnd, hdc, 32, 198, wstr);

	SetTextColor(hdc, colState);
	DrawTextLine(hWnd, hdc, 106, 138, wstrState);

	CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
	if (lpCFlicksyConfig) {
		SetTextColor(hdc, (theme.Colors()).subText);
		DrawTextLine(hWnd, hdc, 106, 167, std::to_wstring(lpCFlicksyConfig->ServerPort()));
		DrawTextLine(hWnd, hdc, 106, 198, lpCFlicksyConfig->WebRoot());
	}

	SelectObject(hdc, hOldFont);
	SetTextColor(hdc, oldtextcolor);
	SetBkColor(hdc, oldbkcolor);
}

void DrawOptionPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme)
{
	HFONT hOldFont = (HFONT)SelectObject(hdc, ghFontBold);
	COLORREF oldtextcolor = SetTextColor(hdc, (theme.Colors()).text);
	COLORREF oldbkcolor = SetBkColor(hdc, (theme.Colors()).panelBg[1]);
	std::wstring wstr = _T("Options");
	DrawTextLine(hWnd, hdc, 287, 102, wstr);

	SetTextColor(hdc, (theme.Colors()).panelText[1]);
	SelectObject(hdc, ghFont);
	wstr = _T("TRANSMISSION");
	DrawTextLine(hWnd, hdc, 287, 138, wstr);
	//wstr = _T("STARTUP");
	//DrawTextLine(hdc, 287, 216, wstr);

	SelectObject(hdc, hOldFont);
	SetTextColor(hdc, oldtextcolor);
	SetBkColor(hdc, oldbkcolor);
}

void DrawQrPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme)
{
	HFONT hOldFont = (HFONT)SelectObject(hdc, ghFontBold);
	COLORREF oldtextcolor = SetTextColor(hdc, (theme.Colors()).text);
	COLORREF oldbkcolor = SetBkColor(hdc, (theme.Colors()).panelBg[2]);
	std::wstring wstr = _T("QR code");
	DrawTextLine(hWnd, hdc, 542, 102, wstr);

	SetTextColor(hdc, (theme.Colors()).panelText[2]);
	CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (lpCSimpleHttpServer)
	{
		if (lpCSimpleHttpServer->IsRunning())
		{
			/*
			std::string ip = GetLocalIPv4();
			std::string port = std::to_string(lpCSimpleHttpServer->GetPort());
			gstrLinkURL = "http://" + ip + ":" + port + "/?token=" + lpCSimpleHttpServer->GetToken();
			gwstrShowURL = Utf8ToWide(ip) + L":" + Utf8ToWide(port);
			*/
			/*
			DrawQrCodeBox(hdc, gstrLinkURL, 588, 134, 110);
			*/
			if (gQRcache.hBitmap)
			{
				HDC memDC = CreateCompatibleDC(hdc);
				HBITMAP old = static_cast<HBITMAP>(SelectObject(memDC, gQRcache.hBitmap));
				SetStretchBltMode(hdc, COLORONCOLOR);
				StretchBlt(hdc,
					DpiScale(hWnd, 588), DpiScale(hWnd, 134),
					DpiScale(hWnd, gQRcache.width), DpiScale(hWnd, gQRcache.height),
					memDC,
					0, 0,
					gQRcache.width, gQRcache.height,
					SRCCOPY);
				SelectObject(memDC, old);
				DeleteDC(memDC);
			}

			SelectObject(hdc, ghFont);
			RECT rc = { 527, 250, 762, 290 };
			DrawTextLine(hWnd, hdc, rc, gwstrShowURL, DT_SINGLELINE | DT_CENTER);
		}
		else {
			SelectObject(hdc, ghFont);
			wstr = _T("Server is stopped.\nStart the server to display the QR code.");
			RECT rc = { 542, 137, 724, 294 };
			DrawTextLine(hWnd, hdc, rc, wstr, DT_WORDBREAK | DT_END_ELLIPSIS);
		}
	}

	SelectObject(hdc, hOldFont);
	SetTextColor(hdc, oldtextcolor);
	SetBkColor(hdc, oldbkcolor);
}

void DrawLogPanel(HWND hWnd, HDC hdc, const CAppColorTheme& theme)
{
	HFONT hOldFont = (HFONT)SelectObject(hdc, ghFontBold);
	COLORREF oldtextcolor = SetTextColor(hdc, (theme.Colors()).text);
	COLORREF oldbkcolor = SetBkColor(hdc, (theme.Colors()).panelBg[3]);
	std::wstring wstr = _T("Logs");
	DrawTextLine(hWnd, hdc, 32, 318, wstr);

	SelectObject(hdc, hOldFont);
	SetTextColor(hdc, oldtextcolor);
	SetBkColor(hdc, oldbkcolor);
}

void DrawQrCodeBox(HDC hdc, const std::string& utf8, int x, int y, int size)
{
    if (utf8.empty() || size <= 0)
        return;

    try
    {
        using qrcodegen::QrCode;
        const QrCode qr = QrCode::encodeText(utf8.c_str(), QrCode::Ecc::MEDIUM);

        const int borderPad = 1;
        const int quietZone = 2;

        const int innerX = x + borderPad;
        const int innerY = y + borderPad;
        const int innerSize = size - borderPad * 2;

        const int modules = qr.getSize();
        const int totalModules = modules + quietZone * 2;
        const int cellSize = (std::max)(1, innerSize / totalModules);
        const int drawSize = cellSize * totalModules;

        const int qrX = innerX + (innerSize - drawSize) / 2;
        const int qrY = innerY + (innerSize - drawSize) / 2;

		HBRUSH hWhiteBrush = (HBRUSH)GetStockObject(WHITE_BRUSH);
		HBRUSH hBlackBrush = (HBRUSH)GetStockObject(BLACK_BRUSH);
		HPEN hGrayPen = (HPEN)CreatePen(PS_SOLID, 0, RGB(128, 128, 128));

		HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hWhiteBrush);
		HPEN hOldPen = (HPEN)SelectObject(hdc, hGrayPen);
		RoundRect(hdc, x, y, x + size, y + size, 12, 12);

		SelectObject(hdc, hBlackBrush);
		SelectObject(hdc, (HPEN)GetStockObject(BLACK_PEN));
		for (int my = 0; my < modules; ++my)
        {
            for (int mx = 0; mx < modules; ++mx)
            {
                if (!qr.getModule(mx, my)) continue;

                const int x1 = qrX + (mx + quietZone) * cellSize;
                const int y1 = qrY + (my + quietZone) * cellSize;
                const int x2 = x1 + cellSize;
                const int y2 = y1 + cellSize;

				Rectangle(hdc, x1, y1, x2, y2);
			}
        }
	
		SelectObject(hdc, hOldBrush);
		SelectObject(hdc, hOldPen);
		DeleteObject(hGrayPen);
	}
	catch (...)
	{
		SetTextColor(hdc, RGB(220, 50, 50));
		SetBkMode(hdc, TRANSPARENT);

		RECT rc = { x, y, x + size, y + size };

		DrawText(
			hdc,
			_T("Failed to generate QR code.\nThe data may be too long."),
			-1,
			&rc,
			DT_CENTER | DT_VCENTER | DT_SINGLELINE
		);
	}
}

void DrawTextLine(HWND hWnd, HDC hdc, int x, int y, const std::wstring& strTextLine, UINT format)
{
	SIZE sz;
	GetTextExtentPoint32(hdc, strTextLine.c_str(), static_cast<int>(strTextLine.length()), &sz);
	RECT rc = { x, y, x + sz.cx + 4, y + sz.cy + 4 };
	DrawTextLine(hWnd, hdc, rc, strTextLine.c_str(), format);
}

void DrawTextLine(HWND hWnd, HDC hdc, RECT& rc, const std::wstring& strTextLine, UINT format)
{
	RECT rcDpi = { 
		DpiScale(hWnd, rc.left),
		DpiScale(hWnd, rc.top),
		DpiScale(hWnd, rc.right),
		DpiScale(hWnd, rc.bottom)
	};
	DrawText(hdc, strTextLine.c_str(), -1, &rcDpi, format);
}

void AddLog(HWND hWnd, const LogType type, const std::wstring& text)
{
	HWND hList = GetDlgItem(hWnd, IDC_LIST_LOG);
	if (!hList) return;

	int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
	if (count >= MAX_LOG_COUNT)
	{
		LPLOGITEM lpli = reinterpret_cast<LPLOGITEM>(SendMessage(hList, LB_GETITEMDATA, 0, 0));
		if (lpli) delete lpli;
		SendMessage(hList, LB_DELETESTRING, 0, 0);
	}

	LPLOGITEM lpli = new LOGITEM;
	if (lpli) {
		lpli->type = type;
		GetLocalTime(&lpli->st);
		lpli->text = text;
		int index = (int)SendMessage(hList, LB_ADDSTRING, 0, (LPARAM)lpli);
		if (index == LB_ERR || index == LB_ERRSPACE)
		{
			delete lpli;
			return;
		}
		SendMessage(hList, LB_SETTOPINDEX, index, 0);

		CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
		if (lpCFlicksyConfig) {
			if (lpCFlicksyConfig->GetLogInput()) {
				logger.Write(type, lpli->st, text);
			}
			else {
				if(type != LogType::Input){
					logger.Write(type, lpli->st, text);
				}
			}
		}
	}
}

COLORREF GetLogColor(LogType type)
{
	switch (type)
	{
	case LogType::Server:
		return RGB(10, 70, 240);

	case LogType::Input:
		return RGB(10, 150, 10);

	case LogType::Error:
		return RGB(220, 50, 50);

	case LogType::Info:
	default:
		return RGB(80, 80, 80);
	}
}

/*----------------------------------------------------------------------------------------
	WinMain
----------------------------------------------------------------------------------------*/
int APIENTRY _tWinMain(HINSTANCE hCurInst, HINSTANCE hPrevInst, LPTSTR lpsCmdLine, int nCmdShow)
{
	if (hPrevInst != NULL) return 0;

	DpiAware();

	HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (FAILED(hr))
		return 0;
	
	HANDLE hMutex = CreateMutex(NULL, TRUE, APP_CLASS);
	if (GetLastError() == ERROR_ALREADY_EXISTS) {
		SetForegroundWindow(FindWindow(APP_CLASS, NULL));
		if (hMutex) CloseHandle(hMutex);
		CoUninitialize();
		return 0;
	}

	WNDCLASSEX wcex;
	HWND hWnd;
	ZeroMemory(&wcex, sizeof(WNDCLASSEX));
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = 0;
	wcex.lpfnWndProc = MainWndProc;
	wcex.hInstance = hCurInst;
	wcex.hIcon = (HICON)LoadImage(hCurInst,
		MAKEINTRESOURCE(IDI_ICON1),
		IMAGE_ICON,
		32, 32,
		LR_DEFAULTCOLOR | LR_SHARED);
	wcex.hCursor = (HCURSOR)LoadImage(NULL,
		MAKEINTRESOURCE(IDC_ARROW),
		IMAGE_CURSOR,
		0, 0,
		LR_DEFAULTCOLOR | LR_SHARED);
	wcex.hbrBackground = NULL;
	wcex.lpszClassName = APP_CLASS;
	wcex.lpszMenuName = NULL;
	wcex.hIconSm = (HICON)LoadImage(hCurInst,
		MAKEINTRESOURCE(IDI_ICON1),
		IMAGE_ICON,
		16, 16,
		LR_DEFAULTCOLOR | LR_SHARED);
	if (!RegisterClassEx(&wcex)) {
		MessageBox(HWND_DESKTOP,
			(LPCTSTR)_T("Error RegisterClassEx"), (LPCTSTR)APP_CLASS,
			MB_OK | MB_ICONSTOP | MB_SYSTEMMODAL);
		CoUninitialize();
		return 0;
	}

	RECT rc = {
		0,
		0,
		780,
		520
	};

	DWORD style =
		WS_OVERLAPPED |
		WS_CAPTION |
		WS_SYSMENU |
		WS_MINIMIZEBOX;

	AdjustWindowRectEx(&rc,
		style,
		TRUE,
		0);

	int windowWidth =
		rc.right - rc.left;
	int windowHeight =
		rc.bottom - rc.top;

	hWnd = CreateWindowEx(0,
		APP_CLASS,
		(LPCTSTR)APP_CLASS,
		style,
		GetSystemMetrics(SM_CXFULLSCREEN) - windowWidth,
		GetSystemMetrics(SM_CYFULLSCREEN) - windowHeight,
		windowWidth, windowHeight,
		NULL,
		NULL,
		hCurInst,
		NULL);
	if (!hWnd) {
		MessageBox(HWND_DESKTOP,
			(LPCTSTR)_T("Error CreateWindowEx"), (LPCTSTR)APP_CLASS,
			MB_OK | MB_ICONSTOP | MB_SYSTEMMODAL);
		CoUninitialize();
		return 0;
	}

	PreCreateWindow(hWnd, lpsCmdLine, nCmdShow);

	MSG msg;
	int nRet;
	while ((nRet = GetMessage(&msg, NULL, 0, 0))) {
		if (nRet < 0) break;
		TranslateMessage(&msg);
		DispatchMessage(&msg);
	}

	if (hMutex) CloseHandle(hMutex);

	CoUninitialize();

	return (int)(msg.wParam);
}

INT_PTR PreCreateWindow(HWND hWnd, LPTSTR lpsCmdLine, int nCmdShow)
{
	gwstrVer = _T("ver ") + GetVersionString(L"ProductVersion");

	AddLog(hWnd, LogType::Info, L"Flicksy started.");

	CTrayIcon* lpCTrayIcon = (CTrayIcon*)GetProp(hWnd, CTRAYICON);
	if (lpCTrayIcon)
	{
		HICON hIcon = (HICON)LoadImage((HINSTANCE)GetWindowLongPtr(hWnd, GWLP_HINSTANCE),
			MAKEINTRESOURCE(IDI_ICON1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
		lpCTrayIcon->Create(hWnd, hIcon, UM_TRAYICON);
	}

	CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
	if (lpCFlicksyConfig)
	{
		logger.SetEnabled(lpCFlicksyConfig->GetLogEnable());
		logger.SetLogFilePath(lpCFlicksyConfig->GetLogFile());

		if (lpCFlicksyConfig->AlwaysOnTop()) SendMessage(hWnd, WM_COMMAND, IDC_CHECK_TOPMOST, 0L);
		if (lpCFlicksyConfig->AutoStartServer()) {
			SendMessage(hWnd, WM_COMMAND, ID_HTTP_START, 0L);
		}
		else {
			ShowWindow(hWnd, nCmdShow);
			UpdateWindow(hWnd);
		}
	}

	return 0;
}

LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_CREATE:
		return (OnCreateWindow(hWnd, msg, wp, lp));
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
		return (OnPaint(hWnd, msg, wp, lp));
	case WM_DPICHANGED:
		return (OnDpiChanged(hWnd, msg, wp, lp));
	case WM_MEASUREITEM:
		return (OnMeasureItem(hWnd, msg, wp, lp));
	case WM_DRAWITEM:
		return (OnDrawItem(hWnd, msg, wp, lp));
	case WM_COMMAND:
		return (OnCommand(hWnd, msg, wp, lp));
	case WM_SIZE:
		if (wp == SIZE_MINIMIZED)
		{
			ShowWindow(hWnd, SW_HIDE);
			break;
		}
		return (DefWindowProc(hWnd, msg, wp, lp));
	//case WM_CTLCOLORBTN:
	case WM_CTLCOLORSTATIC:
		return (OnCtlColor(hWnd, msg, wp, lp));
	case WM_TIMER:
		return (OnTimer(hWnd, msg, wp, lp));
	case UM_HTTPPOPMSG:
		return (OnHttpPopMessage(hWnd, msg, wp, lp));
	case UM_HTTPPOPKEY:
		return (OnHttpPopKey(hWnd, msg, wp, lp));
	case UM_HTTPPOPHOTKEY:
		return (OnHttpPopHotkey(hWnd, msg, wp, lp));
	case UM_HTTPSTATE:
		return (OnHttpState(hWnd, msg, wp, lp));
	case UM_HTTPPOPACTION:
		return (OnHttpPopAction(hWnd, msg, wp, lp));
	case UM_HTTPPOPMEMO:
		return (OnHttpPopMemo(hWnd, msg, wp, lp));
	case UM_HTTPLOG:
		return (OnHttpLog(hWnd, msg, wp, lp));
	case UM_TRAYICON:
		return (OnTrayIcon(hWnd, msg, wp, lp));
	break;
	case WM_ENDSESSION:
	case WM_CLOSE:
		return (OnClose(hWnd, msg, wp, lp));
	case WM_DESTROY:
		return (OnDestroy(hWnd, msg, wp, lp));
	default:
		return (DefWindowProc(hWnd, msg, wp, lp));
	}
	return (0L);
}

LRESULT OnCreateWindow(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if (Gdiplus::GdiplusStartup(&ggdiplusToken, &ggdiplusStartupInput, nullptr) != Gdiplus::Ok)
	{
		return 0L;
	}

	INITCOMMONCONTROLSEX icc;
	icc.dwSize = sizeof(INITCOMMONCONTROLSEX);
	icc.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&icc);

	HINSTANCE hInst = (HINSTANCE)GetWindowLongPtr(hWnd, GWLP_HINSTANCE);

	CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)new CSimpleHttpServer();
	SetProp(hWnd, CSIMPLEHTTPSERVER, lpCSimpleHttpServer);

	CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)new CAppColorTheme();
	SetProp(hWnd, CAPPCOLORTHEME, lpCAppColorTheme);

	CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)new CFlicksyConfig();
	SetProp(hWnd, CFLICKSYCONFIG, lpCFlicksyConfig);

	CMemoManager* lpCMemoManager = (CMemoManager*)new CMemoManager();
	SetProp(hWnd, CMEMOMANAGER, lpCMemoManager);

	CTrayIcon* lpCTrayIcon = (CTrayIcon*)new CTrayIcon();
	SetProp(hWnd, CTRAYICON, lpCTrayIcon);

	lpCSimpleHttpServer->SetActionProvider(
		[lpCFlicksyConfig]()
		{
			return lpCFlicksyConfig->GetActions();
		});

	wchar_t path[MAX_PATH] = {};
	GetModuleFileName(nullptr, path, _countof(path));
	std::filesystem::path flicksytoml = std::filesystem::path(path).parent_path() / L"flicksy.toml";
	lpCFlicksyConfig->Load(flicksytoml);

	lpCMemoManager->Load(lpCFlicksyConfig->GetDataFolder());

	//gnInputInterval = lpCFlicksyConfig->GetInputInterval();
	inputsender.SetInputInterval(lpCFlicksyConfig->GetInputInterval());

	if (CToggleSwitch::RegisterWndClass(hInst)) {
		HWND hSwitch = CToggleSwitch::Create(hWnd, IDC_SWITCH_THEME,
			DpiScale(hWnd, 720),
			DpiScale(hWnd, 508),
			DpiScale(hWnd, 40),
			DpiScale(hWnd, 23));
		CToggleSwitch::SetBgColor(hSwitch, lpCAppColorTheme->Colors().windowBg);
		if (lpCFlicksyConfig->GetTheme() == CFlicksyConfig::Theme::Dark) {
			SendDlgItemMessage(hWnd, IDC_SWITCH_THEME, BM_SETCHECK, static_cast<WPARAM>(BST_CHECKED), 0);
		}
		ApplyTheme(hWnd);
	}

	if (CPopupLayerWnd::RegisterWndClass(hInst)) {
		ghPopupQrWnd = CPopupLayerWnd::Create(hInst);
		CPopupLayerWnd::SetDrawContentsProc(ghPopupQrWnd, DrawQrPopupContents);
	}

	CPngResource png;
	gpBitmapBanner = png.LoadPngBitmap(hInst, IDB_PNG1);
	/*
	ghImgListBtn = png.MakeImageListPng(98, png.LoadPngResource(hInst, IDB_PNG2));
	ghImgListBtnHover = png.MakeImageListPng(98, png.LoadPngResource(hInst, IDB_PNG3));
	ghImgListBtnPressed = png.MakeImageListPng(98, png.LoadPngResource(hInst, IDB_PNG4));
	ghImgListBtnGrayed = png.MakeImageListPng(98, png.LoadPngResource(hInst, IDB_PNG5));
	ghImgListBtnPin = png.MakeImageListPng(16, png.LoadPngResource(hInst, IDB_PNG6));
	*/
	ghImgListBtn = png.LoadPngBitmap(hInst, IDB_PNG2);
	ghImgListBtnHover = png.LoadPngBitmap(hInst, IDB_PNG3);
	ghImgListBtnPressed = png.LoadPngBitmap(hInst, IDB_PNG4);
	ghImgListBtnGrayed = png.LoadPngBitmap(hInst, IDB_PNG5);
	ghImgListBtnPin = png.LoadPngBitmap(hInst, IDB_PNG6);
	gpBitmapBannerDark = png.LoadPngBitmap(hInst, IDB_PNG7);
	gpBitmapConfig = png.LoadPngBitmap(hInst, IDB_PNG9);

	HDC hdc = GetDC(hWnd);
	ghFontBold = CreateFont(-MulDiv((INT_PTR)14, GetDeviceCaps(hdc, LOGPIXELSY), 72),
		0, 0, 0, FW_BOLD,
		FALSE, FALSE, FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_NATURAL_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE,
		_T("Segoe UI"));
	ghFont = CreateFont(-MulDiv((INT_PTR)11, GetDeviceCaps(hdc, LOGPIXELSY), 72),
		0, 0, 0, FW_NORMAL,
		FALSE, FALSE, FALSE,
		DEFAULT_CHARSET,
		OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS,
		CLEARTYPE_NATURAL_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE,
		_T("Segoe UI"));
	ReleaseDC(hWnd, hdc);
	/*
	HWND hEditPort = CreateWindowEx(
		WS_EX_CLIENTEDGE,
		_T("EDIT"),
		_T("10000"),
		WS_CHILD | WS_VISIBLE | ES_READONLY | ES_CENTER | ES_NUMBER,
		DpiScale(hWnd, 105),
		DpiScale(hWnd, 165),
		DpiScale(hWnd, 90),
		DpiScale(hWnd, 26),
		hWnd,
		(HMENU)IDC_EDIT_PORT,
		hInst,
		nullptr);
	SendMessage(hEditPort, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);
	SendMessage(hEditPort, EM_LIMITTEXT, (WPARAM)5, 0L);
	*/
	/*
	HWND hSpinPort = CreateWindowEx(0,
		UPDOWN_CLASS,
		nullptr,
		WS_CHILD | WS_VISIBLE | UDS_ALIGNRIGHT | UDS_SETBUDDYINT | UDS_ARROWKEYS | UDS_HOTTRACK | UDS_WRAP | UDS_NOTHOUSANDS,
		0, 0, 0, 0,
		hWnd,
		(HMENU)IDC_SPIN_PORT,
		hInst,
		nullptr);
	SendMessage(hSpinPort, UDM_SETBUDDY, (WPARAM)hEditPort, 0);
	SendMessage(hSpinPort, UDM_SETRANGE32, 1, 65535);
	SendMessage(hSpinPort, UDM_SETPOS32, 0, 10000);

	int port = lpCFlicksyConfig->ServerPort();
	SetDlgItemInt(hWnd, IDC_EDIT_PORT, port, FALSE);

	HWND hEdiRoot = CreateWindowEx(
		WS_EX_CLIENTEDGE,
		_T("EDIT"),
		lpCFlicksyConfig->WebRoot().c_str(),
		WS_CHILD | WS_VISIBLE | ES_READONLY,
		DpiScale(hWnd, 105),
		DpiScale(hWnd, 196),
		DpiScale(hWnd, 136),
		DpiScale(hWnd, 26),
		hWnd,
		(HMENU)IDC_EDIT_WEBROOT,
		hInst,
		nullptr);
	SendMessage(hEdiRoot, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);
	SendMessage(hEdiRoot, EM_LIMITTEXT, (WPARAM)MAX_PATH, 0L);
	*/
	HWND hBtnStart = CreateWindowEx(0,
		_T("BUTTON"),
		_T("START"),
		WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_OWNERDRAW,
		DpiScale(hWnd, 32),
		DpiScale(hWnd, 238),
		DpiScale(hWnd, 98),
		DpiScale(hWnd, 44),
		hWnd,
		(HMENU)ID_HTTP_START,
		hInst,
		nullptr);
	EnterSubclassButton(hBtnStart);

	HWND hBtnStop = CreateWindowEx(0,
		_T("BUTTON"),
		_T("STOP"),
		WS_CHILD | WS_VISIBLE | WS_DISABLED | BS_PUSHBUTTON | BS_OWNERDRAW,
		DpiScale(hWnd, 142),
		DpiScale(hWnd, 238),
		DpiScale(hWnd, 98),
		DpiScale(hWnd, 44),
		hWnd,
		(HMENU)ID_HTTP_STOP,
		hInst,
		nullptr);
	EnterSubclassButton(hBtnStop);

	HWND hRadio1 = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&SendInput (Default)"),
		WS_CHILD | WS_VISIBLE | WS_GROUP | BS_AUTORADIOBUTTON,
		DpiScale(hWnd, 296),
		DpiScale(hWnd, 160),
		DpiScale(hWnd, 180),
		DpiScale(hWnd, 24),
		hWnd,
		(HMENU)IDC_RADIO_SENDINPUT,
		hInst,
		nullptr);
	SendMessage(hRadio1, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);

	HWND hRadio2 = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&Clipboard (Paste)"),
		WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON,
		DpiScale(hWnd, 296),
		DpiScale(hWnd, 184),
		DpiScale(hWnd, 180),
		DpiScale(hWnd, 24),
		hWnd,
		(HMENU)IDC_RADIO_CLIPBOARD,
		hInst,
		nullptr);
	SendMessage(hRadio2, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);

	CheckRadioButton(hWnd,
		IDC_RADIO_SENDINPUT,
		IDC_RADIO_CLIPBOARD,
		(lpCFlicksyConfig->GetInputMode() == CFlicksyConfig::InputMode::SendInput
			? IDC_RADIO_SENDINPUT : IDC_RADIO_CLIPBOARD));

	HWND hTopMost = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&Always on Top"),
		WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
		DpiScale(hWnd, 750),
		DpiScale(hWnd, 11),
		DpiScale(hWnd, 16),
		DpiScale(hWnd, 16),
		hWnd,
		(HMENU)IDC_CHECK_TOPMOST,
		hInst,
		nullptr);

	HWND hConfig = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&Config"),
		WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
		DpiScale(hWnd, 720),
		DpiScale(hWnd, 11),
		DpiScale(hWnd, 16),
		DpiScale(hWnd, 16),
		hWnd,
		(HMENU)ID_CONFIG,
		hInst,
		nullptr);
	/*
	HWND hChk1 = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&Start server automatically"),
		WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
		296, 238, 200, 24,
		hWnd,
		(HMENU)IDC_CHECK_AUTOSTART,
		hInst,
		nullptr);
	SendMessage(hChk1, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);
	CheckDlgButton(hWnd, IDC_CHECK_AUTOSTART, lpCFlicksyConfig->AutoStartServer() ? BST_CHECKED : BST_UNCHECKED);

	HWND hChk2 = CreateWindowEx(0,
		_T("BUTTON"),
		_T("&Run Flicksy at startup"),
		WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
		296, 262, 200, 24,
		hWnd,
		(HMENU)IDC_CHECK_STARTUP,
		hInst,
		nullptr);
	SendMessage(hChk2, WM_SETFONT, (WPARAM)ghFont, (LPARAM)TRUE);
	CheckDlgButton(hWnd, IDC_CHECK_STARTUP, IsRunAtStartup() ? BST_CHECKED : BST_UNCHECKED);
	*/
	HWND hList = CreateWindowEx(WS_EX_CLIENTEDGE,
		_T("LISTBOX"),
		nullptr,
		WS_CHILD | WS_VISIBLE | WS_VSCROLL |
		LBS_OWNERDRAWFIXED | LBS_NOINTEGRALHEIGHT | LBS_NOSEL,
		DpiScale(hWnd, 32),
		DpiScale(hWnd, 351),
		DpiScale(hWnd, 716),
		DpiScale(hWnd, 128),
		hWnd,
		(HMENU)IDC_LIST_LOG,
		hInst,
		nullptr);

	return (0L);
}

LRESULT OnPaint(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	PAINTSTRUCT ps;
	BeginPaint(hWnd, &ps);

	RECT rc;
	GetClientRect(hWnd, &rc);

	CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!lpCAppColorTheme) {
		EndPaint(hWnd, &ps);
		return 0L;
	}

	HDC hmdc = CreateCompatibleDC(ps.hdc);
	HBITMAP hbmp = CreateCompatibleBitmap(ps.hdc, rc.right, rc.bottom);
	HBITMAP holdbmp = (HBITMAP)SelectObject(hmdc, hbmp);

	DrawBackground(hWnd, hmdc, rc, *lpCAppColorTheme);
	DrawHeader(hWnd, hmdc, rc, *lpCAppColorTheme);
	DrawPanels(hWnd, hmdc, *lpCAppColorTheme);
	DrawServerPanel(hWnd, hmdc, *lpCAppColorTheme);
	DrawOptionPanel(hWnd, hmdc, *lpCAppColorTheme);
	DrawQrPanel(hWnd, hmdc, *lpCAppColorTheme);
	DrawLogPanel(hWnd, hmdc, *lpCAppColorTheme);

	BitBlt(ps.hdc, 0, 0, rc.right, rc.bottom, hmdc, 0, 0, SRCCOPY);

	SelectObject(hmdc, holdbmp);
	DeleteObject(hbmp);
	DeleteDC(hmdc);

	EndPaint(hWnd, &ps);

	return 0L;
}

LRESULT OnDpiChanged(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	/*
	MoveWindow(GetDlgItem(hWnd, IDC_EDIT_PORT),
		DpiScale(hWnd, 105),
		DpiScale(hWnd, 165),
		DpiScale(hWnd, 90),
		DpiScale(hWnd, 26),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_EDIT_WEBROOT),
		DpiScale(hWnd, 105),
		DpiScale(hWnd, 196),
		DpiScale(hWnd, 136),
		DpiScale(hWnd, 26),
		FALSE);
	*/
	MoveWindow(GetDlgItem(hWnd, ID_HTTP_START),
		DpiScale(hWnd, 32),
		DpiScale(hWnd, 238),
		DpiScale(hWnd, 98),
		DpiScale(hWnd, 44),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, ID_HTTP_STOP),
		DpiScale(hWnd, 142),
		DpiScale(hWnd, 238),
		DpiScale(hWnd, 98),
		DpiScale(hWnd, 44),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_RADIO_SENDINPUT),
		DpiScale(hWnd, 296),
		DpiScale(hWnd, 160),
		DpiScale(hWnd, 180),
		DpiScale(hWnd, 24),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_RADIO_CLIPBOARD),
		DpiScale(hWnd, 296),
		DpiScale(hWnd, 184),
		DpiScale(hWnd, 180),
		DpiScale(hWnd, 24),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_CHECK_TOPMOST),
		DpiScale(hWnd, 750),
		DpiScale(hWnd, 11),
		DpiScale(hWnd, 16),
		DpiScale(hWnd, 16),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, ID_CONFIG),
		DpiScale(hWnd, 720),
		DpiScale(hWnd, 11),
		DpiScale(hWnd, 16),
		DpiScale(hWnd, 16),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_LIST_LOG),
		DpiScale(hWnd, 32),
		DpiScale(hWnd, 351),
		DpiScale(hWnd, 716),
		DpiScale(hWnd, 128),
		FALSE);

	MoveWindow(GetDlgItem(hWnd, IDC_SWITCH_THEME),
		DpiScale(hWnd, 720),
		DpiScale(hWnd, 508),
		DpiScale(hWnd, 40),
		DpiScale(hWnd, 23),
		FALSE);

	InvalidateRect(hWnd, NULL, TRUE);

	return 0L;
}

LRESULT OnMeasureItem(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	LPMEASUREITEMSTRUCT p = (LPMEASUREITEMSTRUCT)lp;
	if (p->CtlID == IDC_LIST_LOG)
	{
		p->itemHeight = 22;
		return TRUE;
	}
	return 0L;
}

LRESULT OnDrawItem(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	LPDRAWITEMSTRUCT lpdis = (LPDRAWITEMSTRUCT)lp;
	switch (lpdis->CtlID)
	{
	case ID_HTTP_START:
	case ID_HTTP_STOP:
		return OnDrawStartStopBtn(hWnd, lpdis);
	case IDC_CHECK_TOPMOST:
		return OnDrawTopmost(hWnd, lpdis);
	case ID_CONFIG:
		return OnDrawConfig(hWnd, lpdis);
	case IDC_LIST_LOG:
		return OnDrawListLogs(hWnd, lpdis);
	}
	return (DefWindowProc(hWnd, msg, wp, lp));
}

LRESULT OnDrawStartStopBtn(HWND hWnd, LPDRAWITEMSTRUCT lpdis)
{
	CAppColorTheme* pTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!pTheme) return 0L;

	HDC hdc = lpdis->hDC;
	RECT rc = lpdis->rcItem;
	int w = rc.right - rc.left;
	int h = rc.bottom - rc.top;
	HDC memDC = CreateCompatibleDC(hdc);
	HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
	HBITMAP oldBmp =
		static_cast<HBITMAP>(
			SelectObject(memDC, memBmp));

	FillRect(memDC, &(lpdis->rcItem), pTheme->PanelBrush(0));
	int img = (lpdis->CtlID == ID_HTTP_START ? 0 : 1);
	bool hover = GetWindowLongPtr(lpdis->hwndItem,GWLP_USERDATA) != 0;
	{
		CPngResource png;
		Gdiplus::Graphics g(memDC);
		if (lpdis->itemState & ODS_DISABLED)
		{
			//ImageList_Draw(ghImgListBtnGrayed, img, lpdis->hDC, lpdis->rcItem.left, lpdis->rcItem.top, ILD_TRANSPARENT);
			png.DrawSprite(
				g,
				ghImgListBtnGrayed,
				img,
				lpdis->rcItem.left,
				lpdis->rcItem.top,
				98, 44,
				DpiScale(hWnd, 98),
				DpiScale(hWnd, 44));
		}
		else {
			if (hover) {
				//ImageList_Draw(ghImgListBtnHover, img, lpdis->hDC, lpdis->rcItem.left, lpdis->rcItem.top, ILD_TRANSPARENT);
				png.DrawSprite(
					g,
					ghImgListBtnHover,
					img,
					lpdis->rcItem.left,
					lpdis->rcItem.top,
					98, 44,
					DpiScale(hWnd, 98),
					DpiScale(hWnd, 44));
			}
			else {
				if (lpdis->itemState & ODS_SELECTED) {
					if (!ghImgListBtnPressed) return 0L;
					//ImageList_Draw(ghImgListBtnPressed, img, lpdis->hDC, lpdis->rcItem.left, lpdis->rcItem.top, ILD_TRANSPARENT);
					png.DrawSprite(
						g,
						ghImgListBtnPressed,
						img,
						lpdis->rcItem.left,
						lpdis->rcItem.top,
						98, 44,
						DpiScale(hWnd, 98),
						DpiScale(hWnd, 44));
				}
				else {
					if (!ghImgListBtn) return 0L;
					//ImageList_Draw(ghImgListBtn, img, lpdis->hDC, lpdis->rcItem.left, lpdis->rcItem.top, ILD_TRANSPARENT);
					png.DrawSprite(
						g,
						ghImgListBtn,
						img,
						lpdis->rcItem.left,
						lpdis->rcItem.top,
						98, 44,
						DpiScale(hWnd, 98),
						DpiScale(hWnd, 44));
				}

			}
		}
	}

	BitBlt(hdc,
		rc.left, rc.top,
		w, h,
		memDC,
		0, 0,
		SRCCOPY);

	SelectObject(memDC, oldBmp);
	DeleteObject(memBmp);
	DeleteDC(memDC);

	return 0L;
}

LRESULT OnDrawTopmost(HWND hWnd, LPDRAWITEMSTRUCT lpdis)
{
	CAppColorTheme* pTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!pTheme) return 0L;
	FillRect(lpdis->hDC, &(lpdis->rcItem), pTheme->HeaderBrush());
	if (!ghImgListBtnPin) return 0L;
	BOOL checked = (BOOL)GetWindowLongPtr(lpdis->hwndItem, GWLP_USERDATA);
	int imageIndex = checked ? 0 : 1;
	CPngResource png;
	Gdiplus::Graphics g(lpdis->hDC);
	//ImageList_Draw(ghImgListBtnPin, imageIndex, lpdis->hDC, lpdis->rcItem.left, lpdis->rcItem.top, ILD_TRANSPARENT);
	png.DrawSprite(
		g,
		ghImgListBtnPin,
		imageIndex,
		lpdis->rcItem.left,
		lpdis->rcItem.top,
		16, 16,
		DpiScale(hWnd, 16),
		DpiScale(hWnd, 16));
	return 0L;
}

LRESULT OnDrawConfig(HWND hWnd, LPDRAWITEMSTRUCT lpdis)
{
	CAppColorTheme* pTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!pTheme) return 0L;
	FillRect(lpdis->hDC, &(lpdis->rcItem), pTheme->HeaderBrush());
	if (!gpBitmapConfig) return 0L;
	CPngResource png;
	Gdiplus::Graphics g(lpdis->hDC);
	png.DrawPng(
		g,
		gpBitmapConfig,
		lpdis->rcItem.left,
		lpdis->rcItem.top,
		16, 16);
	return 0L;
}

LRESULT OnDrawListLogs(HWND hWnd, LPDRAWITEMSTRUCT lpdis)
{
	CAppColorTheme* pTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!pTheme) return 0L;

	LPLOGITEM lpli = reinterpret_cast<LPLOGITEM>(lpdis->itemData);
	if (!lpli) return 0L;

	TCHAR text[1024];
	_sntprintf_s(text, _countof(text), _TRUNCATE,
		_T("[%04d/%02d/%02d %02d:%02d:%02d] %s"),
		lpli->st.wYear, lpli->st.wMonth, lpli->st.wDay, 
		lpli->st.wHour, lpli->st.wMinute, lpli->st.wSecond,
		lpli->text.c_str());

	SetBkMode(lpdis->hDC, TRANSPARENT);
	int colOldText = SetTextColor(lpdis->hDC, GetLogColor(lpli->type));
	HFONT hOldFont = (HFONT)SelectObject(lpdis->hDC, ghFont);

	RECT rc = lpdis->rcItem;
	rc.left += 8;

	DrawText(lpdis->hDC,
		text,
		-1,
		&rc,
		DT_SINGLELINE |
		DT_VCENTER |
		DT_NOPREFIX);

	SelectObject(lpdis->hDC, hOldFont);
	SetTextColor(lpdis->hDC, colOldText);

	return TRUE;
}

LRESULT OnCtlColor(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	HDC hdc = (HDC)wp;
	HWND hCtrl = (HWND)lp;
	int id = GetDlgCtrlID(hCtrl);
	CAppColorTheme* pTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!pTheme) return (DefWindowProc(hWnd, msg, wp, lp));

	switch (id)
	{
	case IDC_RADIO_SENDINPUT:
	case IDC_RADIO_CLIPBOARD:
	//case IDC_CHECK_AUTOSTART:
	//case IDC_CHECK_STARTUP:
		SetTextColor(hdc, pTheme->Colors().panelText[1]);
		SetBkColor(hdc, pTheme->Colors().panelBg[1]);
		return (LRESULT)pTheme->PanelBrush(1);
	}

	return (DefWindowProc(hWnd, msg, wp, lp));
}

LRESULT OnTimer(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if (wp == TIMER_ALTACT) {
		KillTimer(hWnd, TIMER_ALTACT);
		if (inputsender.IsAltActive()) {
			inputsender.SendHotkey({
				MAKESENDKEY(VK_TAB, 0),
				MAKESENDKEY(VK_TAB, KEYEVENTF_KEYUP)
				});
			SetTimer(hWnd, TIMER_ALTACT, HOTKEY_REPEAT, nullptr);
		}
	}
	if (wp == TIMER_ALT_FAILSAFE) {
		ReleaseHotkey(hWnd);
		AddLog(hWnd, LogType::Info,
			L"[System] Alt+Tab safety timeout. Alt key released.");
	}
	return (0L);
}

LRESULT OnCommand(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* lpCSimpleHttpServer;
	switch (LOWORD(wp))
	{
	case ID_OPENFLICKSY:
		ShowWindow(hWnd, SW_RESTORE);
		SetForegroundWindow(hWnd);
		break;
	case ID_HTTP_START:
		{
			CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
			if (!lpCFlicksyConfig) {
				MessageBox(hWnd, _T("Flicksy config not found"), APP_CLASS, MB_OK | MB_ICONWARNING);
				break;
			}
			/*
			int port = GetDlgItemInt(hWnd, IDC_EDIT_PORT, nullptr, FALSE);
			if (port <= 0 || port > 65535)
			{
				MessageBox(hWnd, _T("Enter a port number from 1 to 65535"), APP_CLASS, MB_OK | MB_ICONWARNING);
				break;
			}
			TCHAR szRoot[MAX_PATH];
			if (GetDlgItemText(hWnd, IDC_EDIT_WEBROOT, szRoot, _countof(szRoot)) < 1) {
				_tcscpy_s(szRoot, _countof(szRoot), _T("./web"));
			}
			*/
			lpCSimpleHttpServer =
				(CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
			if (lpCSimpleHttpServer) {
				lpCSimpleHttpServer->Start(hWnd, lpCFlicksyConfig->ServerPort(), lpCFlicksyConfig->WebRoot(), lpCFlicksyConfig->UseToken());
			}
		}
		break;
	case ID_HTTP_STOP:
		lpCSimpleHttpServer =
			(CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
		if (lpCSimpleHttpServer) {
			lpCSimpleHttpServer->Stop();
		}
		break;
	case ID_ABOUT:
		MessageBox(hWnd,
			_T("Flicksy\ncopyright 2026 Pol."),
			_T("About Flicksy"),
			MB_OK | MB_ICONINFORMATION
		);
		break;
	case ID_FILE_QUIT:
		SendMessage(hWnd, WM_CLOSE, 0L, 0L);
		break;
	case IDC_CHECK_TOPMOST:
		{
			HWND hCheck = GetDlgItem(hWnd, IDC_CHECK_TOPMOST);
			BOOL checked = (BOOL)GetWindowLongPtr(hCheck, GWLP_USERDATA);
			checked = !checked;
			SetWindowLongPtr(hCheck, GWLP_USERDATA, checked);
			SetWindowPos(hWnd,
				checked ? HWND_TOPMOST : HWND_NOTOPMOST,
				0, 0, 0, 0,
				SWP_NOMOVE |
				SWP_NOSIZE |
				SWP_NOACTIVATE);
			InvalidateRect(hCheck, nullptr, TRUE);
		}
		break;
	case IDC_SWITCH_THEME:
		ApplyTheme(hWnd);
		break;
	case ID_LINK_QRCODE:
		{
			CPopupLayerWnd::StartPopupAnimation(ghPopupQrWnd,
				GetSystemMetrics(SM_CXFULLSCREEN) - 270,
				GetSystemMetrics(SM_CYFULLSCREEN) - 290,
				250, 300,
				CPopupLayerWnd::PopAnim::Show,
				1000 * 30);

			CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
			if (lpCAppColorTheme) {
				CPopupLayerWnd::SetPopupBackgroundColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBg, 255);
				CPopupLayerWnd::SetPopupBorderColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBorder, 255);
				CPopupLayerWnd::SetPopupTextColor(ghPopupQrWnd, lpCAppColorTheme->Colors().text, 255);
				CPopupLayerWnd::SetPopupUserData(ghPopupQrWnd, lpCAppColorTheme);
			}
		}
		break;
	case ID_CONFIG:
		{
			ConfigContext configContext = {
				(CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG),
				(CMemoManager*)GetProp(hWnd, CMEMOMANAGER),
				(CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME)
			};
			ShowConfigDlg(hWnd, &configContext);
		}
		break;
	default:
		return (DefWindowProc(hWnd, msg, wp, lp));
	}
	return (0L);
}

LRESULT OnHttpPopMessage(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (!lpCSimpleHttpServer) return 0L;

	std::string strPop;
	std::wstring wstr;
	if (lpCSimpleHttpServer->PopMessage(strPop)) {
		std::wstring strPopW = TextEncoding::Utf8ToWide(strPop);
		if (SendMessage(GetDlgItem(hWnd, IDC_RADIO_SENDINPUT), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			inputsender.SendUnicodeText(strPopW);
			wstr = L"Send : " + strPopW + L" (SendInput)";
		}
		else {
			inputsender.SendClipboardText(hWnd, strPopW);
			wstr = L"Send : " + strPopW + L" (Clipboard)";;
		}
		AddLog(hWnd, LogType::Input, wstr);
	}

	return (0L);
}

LRESULT OnHttpPopKey(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (!pServer)return 0L;

	WORD vk;
	if (pServer->PopKey(vk))
	{
		inputsender.SendKey(vk);
	}
	return (0L);
}

LRESULT OnHttpPopHotkey(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (!pServer)return 0L;

	std::string str;
	if (pServer->PopHotkey(str))
	{
		if (str == "alt-tab") {
			if (!inputsender.IsAltActive()) {
				inputsender.SendHotkey({
					MAKESENDKEY(VK_MENU, 0),
					MAKESENDKEY(VK_TAB, 0),
					MAKESENDKEY(VK_TAB, KEYEVENTF_KEYUP)
					});
				inputsender.SetAltActive(true);
				KillTimer(hWnd, TIMER_ALT_FAILSAFE);
				KillTimer(hWnd, TIMER_ALTACT);
				SetTimer(hWnd, TIMER_ALT_FAILSAFE, HOTKEY_FAILSAFE_TIMEOUT, nullptr);
				SetTimer(hWnd, TIMER_ALTACT, HOTKEY_FIRST_DELAY, nullptr);
			}
			else {
				inputsender.SendHotkey({
					MAKESENDKEY(VK_TAB, 0),
					MAKESENDKEY(VK_TAB, KEYEVENTF_KEYUP)
					});
			}
		}
		else if (str == "alt-up") {
			ReleaseHotkey(hWnd);
		}
	}
	return (0L);
}

LRESULT OnHttpState(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CTrayIcon* lpCTrayIcon = (CTrayIcon*)GetProp(hWnd, CTRAYICON);
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (pServer) {
		std::wstring wstr;
		switch (pServer->GetState())
		{
		case ServerState::Starting:
			wstr = L"Starting HTTP Server ... (PORT " + std::to_wstring(pServer->GetPort()) + L")";

			if (lpCTrayIcon) {
				std::wstring wstrTip = L"Flicksy\nStarting ...";
				lpCTrayIcon->SetToolTip(wstrTip);
			}
			break;

		case ServerState::Running:
			{
				EnableWindow(GetDlgItem(hWnd, ID_HTTP_START), FALSE);
				EnableWindow(GetDlgItem(hWnd, ID_HTTP_STOP), TRUE);
				wstr = L"HTTP Server Running";

				std::string ip = GetLocalIPv4();
				std::string port = std::to_string(pServer->GetPort());
				gstrLinkURL = "http://" + ip + ":" + port + "/?token=" + pServer->GetToken();
				gwstrShowURL = TextEncoding::Utf8ToWide(ip) + L":" + TextEncoding::Utf8ToWide(port);

				if (lpCTrayIcon) {
					std::wstring wstrTip = L"Flicksy\nRunning\n" + gwstrShowURL;
					lpCTrayIcon->SetToolTip(wstrTip);
					if (!IsWindowVisible(hWnd)) {
						lpCTrayIcon->ShowBalloon(L"Server Started.", gwstrShowURL + L"\nTap/Click to show QR code", NIIF_NONE);
					}
				}

				MakeQrBitmap(gstrLinkURL, 110, gQRcache);
			}
			break;

		case ServerState::Stopping:
			wstr = L"HTTP Server Stopping ...";

			if (lpCTrayIcon) {
				std::wstring wstrTip = L"Flicksy\nStopping ...";
				lpCTrayIcon->SetToolTip(wstrTip);
			}
			break;

		case ServerState::Stopped:
			{
				ReleaseHotkey(hWnd);

				EnableWindow(GetDlgItem(hWnd, ID_HTTP_START), TRUE);
				EnableWindow(GetDlgItem(hWnd, ID_HTTP_STOP), FALSE);

				wstr = L"HTTP Server Stopped";

				CPopupLayerWnd::StartPopupAnimation(ghPopupQrWnd, 0, 0, 0, 0,
					CPopupLayerWnd::PopAnim::Hide);

				CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
				if (lpCAppColorTheme) {
					CPopupLayerWnd::SetPopupBackgroundColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBg, 255);
					CPopupLayerWnd::SetPopupBorderColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBorder, 255);
					CPopupLayerWnd::SetPopupTextColor(ghPopupQrWnd, lpCAppColorTheme->Colors().text, 255);
					CPopupLayerWnd::SetPopupUserData(ghPopupQrWnd, lpCAppColorTheme);
				}

				if (lpCTrayIcon) {
					std::wstring wstrTip = L"Flicksy\nStopped";
					lpCTrayIcon->SetToolTip(wstrTip);
					if (!IsWindowVisible(hWnd)) {
						lpCTrayIcon->ShowBalloon(L"Server Stopped.", L"The HTTP server has stopped.", NIIF_NONE);
					}
				}

				gstrLinkURL.clear();
				gwstrShowURL.clear();
				gQRcache.Clear();
			}
			break;

		case ServerState::Error:
			ReleaseHotkey(hWnd);

			EnableWindow(GetDlgItem(hWnd, ID_HTTP_START), TRUE);
			EnableWindow(GetDlgItem(hWnd, ID_HTTP_STOP), FALSE);

			wstr = L"HTTP Server Error";

			if (lpCTrayIcon) {
				std::wstring wstrTip = L"Flicksy\nHTTP Server Error";
				lpCTrayIcon->SetToolTip(wstrTip);
				if (!IsWindowVisible(hWnd)) {
					lpCTrayIcon->ShowBalloon(L"Server Error.", TextEncoding::Utf8ToWide(pServer->GetLastError()), NIIF_ERROR);
				}
			}
			break;

		}
		AddLog(hWnd, LogType::Server, wstr);
	}

	RECT rcStatus = { 19, 115, 230, 296 };
	RECT rcQr = { 526, 96, 764, 296 };

	InvalidateRect(hWnd, &rcStatus, FALSE);
	InvalidateRect(hWnd, &rcQr, FALSE);

	return 0L;
}

LRESULT OnHttpPopAction(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (pServer) {
		std::wstring wstr;
		size_t id{};
		pServer->PopActions(id);

		CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
		if (lpCFlicksyConfig) {

			if (id >= lpCFlicksyConfig->GetActionSize())
				return 0L;

			const auto& action =
				lpCFlicksyConfig->GetAction(id);

			if (!action.enabled)
				return 0L;

			wstr = L"Execute Action : " + std::to_wstring(id);
			AddLog(hWnd, LogType::Server, wstr);

			ExecuteAction(action);

		}
	}

	return 0L;
}

LRESULT OnHttpPopMemo(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (pServer) {
		MemoRequest memor;
		if (pServer->PopMemo(memor)) {
			CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
			CMemoManager* lpCMemoManager = (CMemoManager*)GetProp(hWnd, CMEMOMANAGER);
			/*
			if (lpCFlicksyConfig && lpCMemoManager)
			{
				MemoItem memo;

				memo.id = lpCMemoManager->MakeMemoId();
				memo.text = std::move(memor.text);
				memo.created = lpCMemoManager->GetCurrentDateTimeString();
				memo.updated = memo.created;

				if (!memor.imageData.empty())
				{
					std::filesystem::path dataFolder = lpCFlicksyConfig->GetResolvedDataFolder();
					std::filesystem::path attachmentFolder =
						dataFolder / L"attachments";
					try
					{
						if (!std::filesystem::exists(
							attachmentFolder))
						{
							std::filesystem::create_directories(
								attachmentFolder);
						}

						std::wstring fileName{};
						if (memor.imageContentType == "image/jpeg") {
							fileName = memo.id + L".jpg";
						}
						if (memor.imageContentType == "image/png") {
							fileName = memo.id + L".png";
						}
						if (memor.imageContentType == "image/webp") {
							fileName = memo.id + L".webp";
						}

						std::filesystem::path filePath =
							attachmentFolder / fileName;

						std::ofstream ofs(
							filePath,
							std::ios::binary |
							std::ios::trunc);

						if (ofs)
						{
							ofs.write(
								memor.imageData.data(),
								static_cast<std::streamsize>(
									memor.imageData.size()));

							if (ofs.good())
							{
								memo.attachments.push_back(
									std::filesystem::path(
										L"attachments") /
									fileName);
							}
						}
					}
					catch (...)
					{
					}
				}

				lpCMemoManager->AddMemo(memo);
			}
			*/
			CommitMemoReq(hWnd, lpCMemoManager, lpCFlicksyConfig, std::move(memor));
		}
	}

	return 0L;
}

bool CommitMemoReq(HWND hWnd,
	CMemoManager* pMemoManager,
	CFlicksyConfig* pConfig,
	MemoRequest&& request)
{
	if (pConfig && pMemoManager)
	{
		MemoItem memo;

		memo.id = pMemoManager->MakeMemoId();
		memo.text = std::move(request.text);
		memo.created = pMemoManager->GetCurrentDateTimeString();
		memo.updated = memo.created;

		if (!request.imageData.empty())
		{
			std::filesystem::path dataFolder = pConfig->GetResolvedDataFolder();
			std::filesystem::path attachmentFolder =
				dataFolder / L"attachments";
			try
			{
				if (!std::filesystem::exists(
					attachmentFolder))
				{
					std::filesystem::create_directories(
						attachmentFolder);
				}

				std::wstring fileName{};
				if (request.imageContentType == "image/jpeg") {
					fileName = memo.id + L".jpg";
				}
				else if (request.imageContentType == "image/png") {
					fileName = memo.id + L".png";
				}
				else if (request.imageContentType == "image/webp") {
					fileName = memo.id + L".webp";
				}
				else {
					std::wstring wstr = L"Unrecognized image format. " + TextEncoding::Utf8ToWide(request.imageContentType);
					AddLog(hWnd, LogType::Server, wstr);
					return false;
				}

				std::filesystem::path filePath =
					attachmentFolder / fileName;

				std::ofstream ofs(
					filePath,
					std::ios::binary |
					std::ios::trunc);

				if (ofs)
				{
					ofs.write(
						request.imageData.data(),
						static_cast<std::streamsize>(
							request.imageData.size()));

					if (ofs.good())
					{
						memo.attachments.push_back(
							std::filesystem::path(
								L"attachments") /
							fileName);
					}
				}
			}
			catch (...)
			{
				return false;
			}
		}

		pMemoManager->AddMemo(memo);
	}
	return true;
}

LRESULT OnHttpLog(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	CSimpleHttpServer* pServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	if (pServer) {
		std::string str;
		pServer->PopLog(str);
		std::wstring wstr = TextEncoding::Utf8ToWide(str);
		AddLog(hWnd, LogType::Info, wstr);
	}

	return 0L;
}

LRESULT OnTrayIcon(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	UINT traymsg = LOWORD(lp);
	switch (traymsg)
	{
	case WM_LBUTTONDBLCLK:
		ShowWindow(hWnd, SW_RESTORE);
		SetForegroundWindow(hWnd);
		break;
	case WM_CONTEXTMENU:
	case WM_RBUTTONUP:
		{
			CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
			if (lpCSimpleHttpServer)
			{
				POINT pt;
				GetCursorPos(&pt);
				CTrayIcon* lpCTrayIcon = (CTrayIcon*)GetProp(hWnd, CTRAYICON);
				if (lpCTrayIcon) {
					lpCTrayIcon->ShowContextMenu(pt,
						{
							static_cast<DWORD>(lpCSimpleHttpServer->IsRunning() ? ID_HTTP_START : ID_HTTP_STOP),
							static_cast<DWORD>(IsWindowVisible(hWnd) ? ID_LINK_QRCODE : 0)
						}
					);
				}
			}
		}
		break;
	case NIN_BALLOONUSERCLICK:
		{
			CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
			if (lpCSimpleHttpServer)
			{
				if (lpCSimpleHttpServer->IsRunning()) {
					Sleep(1000);
					CPopupLayerWnd::StartPopupAnimation(ghPopupQrWnd,
						GetSystemMetrics(SM_CXFULLSCREEN) - 270,
						GetSystemMetrics(SM_CYFULLSCREEN) - 290,
						250, 300,
						CPopupLayerWnd::PopAnim::Show, 
						1000 * 30);

					CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
					if (lpCAppColorTheme) {
						CPopupLayerWnd::SetPopupBackgroundColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBg, 255);
						CPopupLayerWnd::SetPopupBorderColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBorder, 255);
						CPopupLayerWnd::SetPopupTextColor(ghPopupQrWnd, lpCAppColorTheme->Colors().text, 255);
						CPopupLayerWnd::SetPopupUserData(ghPopupQrWnd, lpCAppColorTheme);
					}
				}
			}
		}
		break;
	}
	return 0L;
}

LRESULT OnClose(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	ReleaseHotkey(hWnd);

	CSimpleHttpServer* lpCSimpleHttpServer = (CSimpleHttpServer*)GetProp(hWnd, CSIMPLEHTTPSERVER);
	CFlicksyConfig* lpCFlicksyConfig = (CFlicksyConfig*)GetProp(hWnd, CFLICKSYCONFIG);
	CMemoManager* lpCMemoManager= (CMemoManager*)GetProp(hWnd, CMEMOMANAGER);

	LeaveSubclassButton(GetDlgItem(hWnd, ID_HTTP_START));
	LeaveSubclassButton(GetDlgItem(hWnd, ID_HTTP_STOP));

	if (lpCSimpleHttpServer)
	{
		lpCSimpleHttpServer->Stop();

		if (lpCMemoManager)
		{
			MemoRequest memor;
			while (lpCSimpleHttpServer->PopMemo(memor))
			{
				CommitMemoReq(hWnd, lpCMemoManager, lpCFlicksyConfig, std::move(memor));
			}
		}

		RemoveProp(hWnd, CSIMPLEHTTPSERVER);
		delete lpCSimpleHttpServer;
	}

	if (lpCMemoManager)
	{
		if (lpCFlicksyConfig)
		{
			std::wstring dataFolder = lpCFlicksyConfig->GetDataFolder();
			lpCMemoManager->Save(dataFolder);
		}

		RemoveProp(hWnd, CMEMOMANAGER);
		delete lpCMemoManager;
	}

	if (lpCFlicksyConfig)
	{
		//lpCFlicksyConfig->SetServerPort(GetDlgItemInt(hWnd, IDC_EDIT_PORT, nullptr, FALSE));

		//TCHAR szRoot[MAX_PATH];
		//GetDlgItemText(hWnd, IDC_EDIT_WEBROOT, szRoot, _countof(szRoot));
		//lpCFlicksyConfig->SetWebRoot(szRoot);

		lpCFlicksyConfig->SetInputMode(IsDlgButtonChecked(hWnd, IDC_RADIO_CLIPBOARD) == BST_CHECKED
			? CFlicksyConfig::InputMode::Clipboard : CFlicksyConfig::InputMode::SendInput);

		lpCFlicksyConfig->SetAlwaysOnTop(static_cast<bool>(GetWindowLongPtr(GetDlgItem(hWnd, IDC_CHECK_TOPMOST), GWLP_USERDATA)));

		/*
		lpCFlicksyConfig->SetAutoStartServer(IsDlgButtonChecked(hWnd, IDC_CHECK_AUTOSTART) == BST_CHECKED);

		if (IsDlgButtonChecked(hWnd, IDC_CHECK_STARTUP) == BST_CHECKED) {
			SetRunAtStartup(true);
		}
		else {
			SetRunAtStartup(false);
		}
		*/

		HWND hSwitch = GetDlgItem(hWnd, IDC_SWITCH_THEME);
		lpCFlicksyConfig->SetTheme(CToggleSwitch::IsChecked(hSwitch)
			? CFlicksyConfig::Theme::Dark : CFlicksyConfig::Theme::Light);

		lpCFlicksyConfig->Save();

		RemoveProp(hWnd, CFLICKSYCONFIG);
		delete lpCFlicksyConfig;
	}

	CAppColorTheme* lpCAppColorTheme  = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (lpCAppColorTheme)
	{
		RemoveProp(hWnd, CAPPCOLORTHEME);
		delete lpCAppColorTheme;
	}

	HWND hList = GetDlgItem(hWnd, IDC_LIST_LOG);
	if (hList)
	{
		int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
		for(int i = 0; i < count; i++)
		{
			LPLOGITEM lpli = reinterpret_cast<LPLOGITEM>(SendMessage(hList, LB_GETITEMDATA, 0, 0));
			if (lpli) delete lpli;
			SendMessage(hList, LB_DELETESTRING, 0, 0);
		}
	}

	CTrayIcon* lpCTrayIcon = (CTrayIcon*)GetProp(hWnd, CTRAYICON);
	if (lpCTrayIcon)
	{
		RemoveProp(hWnd, CTRAYICON);
		delete lpCTrayIcon;
	}

	if (gpBitmapBanner) delete gpBitmapBanner;
	/*
	if (ghImgListBtn) ImageList_Destroy(ghImgListBtn);
	if (ghImgListBtnHover) ImageList_Destroy(ghImgListBtnHover);
	if (ghImgListBtnPressed) ImageList_Destroy(ghImgListBtnPressed);
	if (ghImgListBtnGrayed) ImageList_Destroy(ghImgListBtnGrayed);
	if (ghImgListBtnPin) ImageList_Destroy(ghImgListBtnPin);
	*/
	if (ghImgListBtn) delete ghImgListBtn;
	if (ghImgListBtnHover) delete ghImgListBtnHover;
	if (ghImgListBtnPressed) delete ghImgListBtnPressed;
	if (ghImgListBtnGrayed) delete ghImgListBtnGrayed;
	if (ghImgListBtnPin) delete ghImgListBtnPin;
	if (gpBitmapBannerDark) delete gpBitmapBannerDark;
	if (gpBitmapConfig) delete gpBitmapConfig;
	if (ghFontBold) DeleteObject(ghFontBold);
	if (ghFont) DeleteObject(ghFont);

	if (ghPopupQrWnd)
	{
		DestroyWindow(ghPopupQrWnd);
		ghPopupQrWnd = nullptr;
	}

	gQRcache.Clear();

	Gdiplus::GdiplusShutdown(ggdiplusToken);

	DestroyWindow(hWnd);

	return (0L);
}

LRESULT OnDestroy(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp)
{
	PostQuitMessage(0);
	return (0L);
}

void EnterSubclassButton(HWND hButton)
{
	WNDPROC oldProc = reinterpret_cast<WNDPROC>(SetWindowLongPtr(hButton, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(StartStopBtnProc)));
	SetProp(hButton, BUTTONSUBCLASS, reinterpret_cast<HANDLE>(oldProc));
	SetWindowLongPtr(hButton, GWLP_USERDATA, FALSE);
}

void LeaveSubclassButton(HWND hButton)
{
	WNDPROC oldProc = reinterpret_cast<WNDPROC>(GetProp(hButton, BUTTONSUBCLASS));
	if (oldProc) {
		SetWindowLongPtr(hButton, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(oldProc));
	}
}

LRESULT CALLBACK StartStopBtnProc(HWND hBtn, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
	case WM_MOUSEMOVE:
		{
			bool hover = (GetWindowLongPtr(hBtn, GWLP_USERDATA) != 0);
			if (!hover)
			{
				SetWindowLongPtr(hBtn, GWLP_USERDATA, TRUE);
				TRACKMOUSEEVENT tme{};
				tme.cbSize = sizeof(tme);
				tme.dwFlags = TME_LEAVE;
				tme.hwndTrack = hBtn;
				TrackMouseEvent(&tme);
				InvalidateRect(hBtn, NULL, FALSE);
			}
		}
		break;

	case WM_MOUSELEAVE:
		SetWindowLongPtr(hBtn, GWLP_USERDATA, FALSE);
		InvalidateRect(hBtn, NULL, FALSE);
		break;
	}

	WNDPROC oldProc = reinterpret_cast<WNDPROC>(GetProp(hBtn, BUTTONSUBCLASS));
	return CallWindowProc(oldProc, hBtn, uMsg, wParam, lParam);
}
/*
bool SetRunAtStartup(bool enabled)
{
	HKEY hKey = nullptr;

	if (RegOpenKeyEx(HKEY_CURRENT_USER,
		REG_STARTUP,
		0,
		KEY_SET_VALUE,
		&hKey) != ERROR_SUCCESS)
	{
		return false;
	}

	LONG result;
	if (enabled)
	{
		TCHAR exePath[MAX_PATH] = {};
		GetModuleFileName(
			nullptr,
			exePath,
			_countof(exePath));

		std::basic_string<TCHAR> value = _T("\"");
		value += exePath;
		value += _T("\"");

		result = RegSetValueEx(hKey,
			REG_VALUE,
			0,
			REG_SZ,
			reinterpret_cast<const BYTE*>(value.c_str()),
			static_cast<DWORD>((value.size() + 1) * sizeof(TCHAR)));
	}
	else
	{
		result = RegDeleteValue(hKey,
			REG_VALUE);
		if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
	}

	RegCloseKey(hKey);

	return result == ERROR_SUCCESS;
}
*/
bool MakeQrBitmap(const std::string& text, int size, QrBitmapCache& cache)
{
	cache.Clear();

	using qrcodegen::QrCode;

	QrCode qr = QrCode::encodeText(text.c_str(), QrCode::Ecc::MEDIUM);

	BITMAPINFO bmi{};
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = size;
	bmi.bmiHeader.biHeight = -size;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = nullptr;

	HDC hdc = GetDC(nullptr);

	HBITMAP hBitmap = CreateDIBSection(hdc,
			&bmi,
			DIB_RGB_COLORS,
			&bits,
			nullptr,
			0);

	ReleaseDC(nullptr, hdc);

	if (!hBitmap) return false;

	auto* px = static_cast<DWORD*>(bits);

	for (int i = 0; i < size * size; ++i) px[i] = 0xFFFFFFFF;

	constexpr int quietZone = 2;

	const int modules = qr.getSize();
	const int totalModules = modules + quietZone * 2;
	const int cell = (std::max)(1, size / totalModules);
	const int drawSize = cell * totalModules;
	const int offsetX = (size - drawSize) / 2;
	const int offsetY = (size - drawSize) / 2;

	for (int my = 0; my < modules; ++my)
	{
		for (int mx = 0; mx < modules; ++mx)
		{
			if (!qr.getModule(mx, my)) continue;

			const int x0 = offsetX + (mx + quietZone) * cell;
			const int y0 = offsetY + (my + quietZone) * cell; 

			for (int yy = 0; yy < cell; ++yy)
			{
				DWORD* row = px + (y0 + yy) * size + x0;

				for (int xx = 0; xx < cell; ++xx)
				{
					row[xx] = 0xFF000000;
				}
			}
		}
	}

	cache.hBitmap = hBitmap;
	cache.width = size;
	cache.height = size;

	return true;
}
/*
bool IsRunAtStartup()
{
	HKEY hKey = nullptr;

	if (RegOpenKeyEx(HKEY_CURRENT_USER,
		REG_STARTUP,
		0,
		KEY_QUERY_VALUE,
		&hKey) != ERROR_SUCCESS)
	{
		return false;
	}

	TCHAR exePath[MAX_PATH] = {};
	DWORD type = 0;
	DWORD size = sizeof(exePath);

	LONG result = RegQueryValueEx(hKey,
		REG_VALUE,
		nullptr,
		&type,
		reinterpret_cast<BYTE*>(exePath),
		&size);

	RegCloseKey(hKey);

	if (result != ERROR_SUCCESS || type != REG_SZ)
		return false;

	TCHAR cmpPath[MAX_PATH] = {};
	GetModuleFileName(nullptr, cmpPath, _countof(cmpPath));
	std::basic_string<TCHAR> value = _T("\"");
	value += cmpPath;
	value += _T("\"");

	return _tcscmp(exePath, value.c_str()) == 0;
}
*/
void ApplyTheme(HWND hWnd)
{
	CAppColorTheme* lpCAppColorTheme = (CAppColorTheme*)GetProp(hWnd, CAPPCOLORTHEME);
	if (!lpCAppColorTheme) return;

	HWND hSwitch = GetDlgItem(hWnd, IDC_SWITCH_THEME);
	if (!hSwitch) return;

	bool bDark = CToggleSwitch::IsChecked(hSwitch);

	if (bDark && lpCAppColorTheme->Mode() == ColorMode::Light) {
		lpCAppColorTheme->SetMode(ColorMode::Dark);
	}
	else {
		if (!bDark && lpCAppColorTheme->Mode() == ColorMode::Dark) {
			lpCAppColorTheme->SetMode(ColorMode::Light);
		}
	}
	CToggleSwitch::SetBgColor(hSwitch, lpCAppColorTheme->Colors().windowBg);

	CPopupLayerWnd::SetPopupBackgroundColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBg, 255);
	CPopupLayerWnd::SetPopupBorderColor(ghPopupQrWnd, lpCAppColorTheme->Colors().headerBorder, 255);
	CPopupLayerWnd::SetPopupTextColor(ghPopupQrWnd, lpCAppColorTheme->Colors().text, 255);
	CPopupLayerWnd::SetPopupUserData(ghPopupQrWnd, lpCAppColorTheme);

	InvalidateRect(hWnd, nullptr, TRUE);
	return;
}

void DrawQrPopupContents(Gdiplus::Graphics& g, int width, int height, LPVOID lpVoid)
{
	CPopupLayerWnd::POP_ANIM_DATA* pAnim = reinterpret_cast<CPopupLayerWnd::POP_ANIM_DATA*>(lpVoid);
	if (!pAnim) return;

	constexpr int marginx = 40;
	constexpr int marginy = 8;
	constexpr int gap = 10;
	constexpr int urlHeight = 28;
	constexpr int tailHeight = 20;

	int y = marginy;

	CAppColorTheme* lpCAppColorTheme = reinterpret_cast<CAppColorTheme*>(pAnim->userData);
	if (lpCAppColorTheme)
	{
		Gdiplus::Bitmap* pBanner =
			(lpCAppColorTheme->Mode() == ColorMode::Dark)
			? gpBitmapBannerDark
			: gpBitmapBanner;

		if (pBanner)
		{
			int bannerW = width - marginx * 2;

			int bannerH =
				static_cast<int>(
					static_cast<double>(bannerW)
					/ pBanner->GetWidth()
					* pBanner->GetHeight());

			g.DrawImage(
				pBanner,
				marginx,
				y,
				bannerW,
				bannerH);

			y += bannerH + gap;
		}
	}

	int bodyBottom = height;
	int availableH = bodyBottom - y - gap - urlHeight - marginy;
	int qrSize = (std::min)(width - marginx * 2, availableH);
	int qrX = (width - qrSize) / 2;
	if (gQRcache.hBitmap)
	{
		Gdiplus::Bitmap bmp(gQRcache.hBitmap, nullptr);

		g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);

		g.DrawImage(&bmp,
			qrX, y,
			qrSize, qrSize);

		Gdiplus::Pen borderPen(pAnim->borderColor, 1.0f);

		g.DrawRectangle(&borderPen,
			qrX, y,
			qrSize - 1, qrSize - 1);

		y += qrSize + gap;

		Gdiplus::Font font(_T("Segoe UI"),
			11.0f,
			Gdiplus::FontStyleRegular,
			Gdiplus::UnitPoint);

		Gdiplus::SolidBrush textBrush(pAnim->textColor);

		Gdiplus::RectF rcText(
			static_cast<Gdiplus::REAL>(marginx),
			static_cast<Gdiplus::REAL>(y),
			static_cast<Gdiplus::REAL>(width - marginx * 2),
			static_cast<Gdiplus::REAL>(urlHeight));

		Gdiplus::StringFormat format;

		format.SetAlignment(Gdiplus::StringAlignmentCenter);
		format.SetLineAlignment(Gdiplus::StringAlignmentCenter);

		g.DrawString(gwstrShowURL.c_str(),
			-1,
			&font,
			rcText,
			&format,
			&textBrush);
	}
	else {

		Gdiplus::Font font(_T("Segoe UI"),
			11.0f,
			Gdiplus::FontStyleRegular,
			Gdiplus::UnitPoint);

		Gdiplus::SolidBrush textBrush(pAnim->textColor);

		Gdiplus::RectF rcText(
			static_cast<Gdiplus::REAL>(marginx),
			static_cast<Gdiplus::REAL>(y),
			static_cast<Gdiplus::REAL>(width - marginx * 2),
			static_cast<Gdiplus::REAL>(availableH));

		Gdiplus::StringFormat format;

		format.SetAlignment(Gdiplus::StringAlignmentCenter);
		format.SetLineAlignment(Gdiplus::StringAlignmentCenter);

		g.DrawString(_T("Server is stopped.\nStart the server to display the QR code."),
			-1,
			&font,
			rcText,
			&format,
			&textBrush);

	}
}

bool ExecuteAction(const ActionConfig& action)
{
	switch (action.type)
	{
	case ActionType::Url:
	case ActionType::Application:
	case ActionType::Folder:
		{
			SHELLEXECUTEINFO sei{};
			sei.cbSize = sizeof(sei);
			sei.fMask = SEE_MASK_NOCLOSEPROCESS;
			sei.lpVerb = L"open";
			sei.lpFile = action.value.c_str();
			sei.lpParameters = nullptr;
			sei.nShow = SW_SHOWNORMAL;
			if (!ShellExecuteEx(&sei))
			{
				return false;
			}
			return true;
		}
		break;

	case ActionType::Lock:
		LockWorkStation();
		return true;

	case ActionType::Shutdown:
		EnableShutdownPrivilege();
		ExitWindowsEx(EWX_SHUTDOWN | EWX_FORCEIFHUNG,
			SHTDN_REASON_MAJOR_APPLICATION | SHTDN_REASON_MINOR_MAINTENANCE | SHTDN_REASON_FLAG_PLANNED);
		return true;

	}

	return false;
}

bool EnableShutdownPrivilege()
{
	HANDLE hToken{};

	if (!OpenProcessToken(
		GetCurrentProcess(),
		TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
		&hToken))
	{
		return false;
	}

	TOKEN_PRIVILEGES tp{};
	tp.PrivilegeCount = 1;

	if (!LookupPrivilegeValue(
		nullptr,
		SE_SHUTDOWN_NAME,
		&tp.Privileges[0].Luid))
	{
		CloseHandle(hToken);
		return false;
	}

	tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

	AdjustTokenPrivileges(
		hToken,
		FALSE,
		&tp,
		0,
		nullptr,
		nullptr);

	DWORD err = GetLastError();

	CloseHandle(hToken);

	return err == ERROR_SUCCESS;
}
