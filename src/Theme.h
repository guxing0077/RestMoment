#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

// 界面配色与字体
namespace Theme {
  constexpr COLORREF Bg = RGB(0xF7, 0xF4, 0xEF);
  constexpr COLORREF Card = RGB(0xFF, 0xFF, 0xFF);
  constexpr COLORREF Accent = RGB(0x2F, 0x6F, 0x5E);
  constexpr COLORREF AccentHover = RGB(0x25, 0x5A, 0x4C);
  constexpr COLORREF Text = RGB(0x1E, 0x2A, 0x24);
  constexpr COLORREF Muted = RGB(0x6B, 0x7A, 0x73);
  constexpr COLORREF Line = RGB(0xE4, 0xE0, 0xD8);

  inline Gdiplus::Color Gp(COLORREF c, BYTE a = 255) {
    return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
  }

  inline const wchar_t* FontUi() { return L"Microsoft YaHei UI"; }
  inline const wchar_t* FontUiAlt() { return L"Segoe UI"; }

  inline HFONT MakeFont(int px, int weight) {
    HFONT f = CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
      CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, FontUi());
    if (!f) {
      f = CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, FontUiAlt());
    }
    return f;
  }

  inline void FillRoundRect(Gdiplus::Graphics& g, const Gdiplus::Brush& brush,
                            int x, int y, int w, int h, int radius) {
    Gdiplus::GraphicsPath path;
    int d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.FillPath(&brush, &path);
  }

  inline void DrawRoundRect(Gdiplus::Graphics& g, const Gdiplus::Pen& pen,
                            int x, int y, int w, int h, int radius) {
    Gdiplus::GraphicsPath path;
    int d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    g.DrawPath(&pen, &path);
  }

  // UniformToFill 绘制壁纸
  inline void DrawImageCover(Gdiplus::Graphics& g, Gdiplus::Image* img, int cw, int ch) {
    if (!img) {
      Gdiplus::SolidBrush b(Gdiplus::Color(255, 0, 0, 0));
      g.FillRectangle(&b, 0, 0, cw, ch);
      return;
    }
    UINT iw = img->GetWidth(), ih = img->GetHeight();
    if (iw == 0 || ih == 0) return;
    double sx = (double)cw / iw, sy = (double)ch / ih;
    double s = sx > sy ? sx : sy;
    int dw = (int)(iw * s + 0.5), dh = (int)(ih * s + 0.5);
    int dx = (cw - dw) / 2, dy = (ch - dh) / 2;
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.DrawImage(img, dx, dy, dw, dh);
  }
}
