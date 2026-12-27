#include "GUI.h"
#include "GUIRuntime.h"
#include "GUIScreen.h"
#include "../engine/gl_tex.h"
#include "../engine/qgl.h"
#include <GL/gl.h>
#include <ctype.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "../Gbx/Jade/Memory.h"
#include "../Gbx/Jade/String.h"

#define GUI_CAPTION_LENGTH	200
#define GUI_FONT_WIDTH		256
#define GUI_FONT_GLYPHS		256

struct GUIFontGlyph
{
	unsigned char x;
	signed char y;
	short width;
};

struct GUIFont
{
	int width, height;
	int rowCount, rowHeight;
	GUIFontGlyph glyphs[GUI_FONT_GLYPHS];
};

struct GUICaptionIcon
{
	const char* pName;
	int width, height;
	int left, top, right, bottom;
};

const GUICaptionIcon g_GUICaptionIcons[] =
{
	{ "N", 0, 0, 0, 0, 0, 0 },
	{ "X_BUTTON", 22, 22, 105, 85, 127, 107 },
	{ "TRI_BUTTON", 22, 22, 70, 108, 91, 129 },
	{ "SQUARE_BUTTON", 22, 22, 91, 108, 110, 128 },
	{ "CIRCLE_BUTTON", 22, 22, 110, 107, 129, 127 },
	{ "START_BUTTON", 25, 21, 1, 90, 26, 111 },
	{ "SELECT_BUTTON", 25, 21, 1, 66, 26, 88 },
	{ "DPAD_UP", 16, 17, 54, 110, 69, 127 },
	{ "DPAD_DOWN", 16, 17, 38, 110, 52, 127 },
	{ "DPAD_LEFT", 18, 16, 1, 112, 19, 127 },
	{ "DPAD_RIGHT", 18, 16, 20, 112, 37, 127 },
	{ "R1_BUTTON", 30, 18, 29, 66, 59, 84 },
	{ "R2_BUTTON", 28, 23, 94, 0, 124, 18 },
	{ "R3_BUTTON", 21, 21, 84, 84, 105, 107 },
	{ "L1_BUTTON", 30, 18, 29, 86, 59, 104 },
	{ "L2_BUTTON", 28, 23, 94, 30, 124, 48 },
	{ "L3_BUTTON", 21, 21, 62, 85, 83, 108 }
};

GUIFont* g_pGUICaptionFont;
int g_iGUICaptionFontTexture;
float g_flGUICaptionFontInvHeight;

/*
===================
GUI_LoadCaptionFont
===================
*/
int GUI_LoadCaptionFont( void )
{
	if (g_iGUICaptionFontTexture)
		return 1;

	void* pData = 0;
	int size = 0;

	SystemPak_GetFile("fonts/alphafont.psf", &pData, &size);

	if (!pData || size < (int)sizeof(GUIFont))
		return 0;

	GUIFont header;
	memcpy(&header, pData, sizeof(header));

	if (header.height <= 0 || header.height > (size - (int)sizeof(GUIFont)) / GUI_FONT_WIDTH - 4)
		return 0;

	GUIFont* pFont = (GUIFont*)pData;

	if ((uintptr_t)pData & 15)
	{
		pFont = (GUIFont*)memalign(64, size);
		if (!pFont)
			return 0;

		memcpy(pFont, pData, size);
	}

	unsigned char* pPixels = (unsigned char*)(pFont + 1);
	unsigned char* pPalette = pPixels + GUI_FONT_WIDTH * pFont->height;
	char name[] = "alphafont";

	g_iGUICaptionFontTexture = GL_LoadTexture(name, GLT_SPRITE, GUI_FONT_WIDTH, pFont->height, pPixels, pPalette, 0);
	if (!g_iGUICaptionFontTexture)
	{
		if (pFont != pData)
			Jade_AlignedFree(pFont);

		return 0;
	}

	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	g_pGUICaptionFont = pFont;

	void* pMetrics = 0;
	int iMetricSize = 0;

	SystemPak_GetFile("fonts/creditsfont.psf", &pMetrics, &iMetricSize);
	int height = 0;

	if (pMetrics && iMetricSize >= (int)sizeof(GUIFont))
		memcpy(&height, (unsigned char*)pMetrics + sizeof(int), sizeof(int));

	g_flGUICaptionFontInvHeight = 1.0f / (height > 0 ? height : pFont->height);
	return 1;
}

/*
=====================
GUI_CaptionGlyphIndex
=====================
*/
int GUI_CaptionGlyphIndex( int ch )
{
	if (ch >= 191)
		return ch - 63;

	if (ch == 161)
		ch = 193;

	return ch;
}

/*
======================================
CGUIElementCaption::CGUIElementCaption
======================================
*/
CGUIElementCaption::CGUIElementCaption( CGUIScreen* pScreen )
{
	m_fInitialized = 0;
	m_pScreen = pScreen;
	m_fText = 0;
	m_pszText = 0;
	m_iParamCount = 0;
	m_ppParams = 0;
}

/*
======================================
CGUIElementCaption::CGUIElementCaption
======================================
*/
CGUIElementCaption::CGUIElementCaption( const CGUIElementCaption& other )
{
	m_fInitialized = 0;
	m_pScreen = other.m_pScreen;
	m_fText = other.m_fText;
	m_pszText = m_fText ? Jade_CloneString(other.m_pszText) : 0;
	m_iParamCount = 0;
	m_ppParams = 0;
	m_flScaleX = other.m_flScaleX;
	m_flScaleY = other.m_flScaleY;
	m_flWrap = other.m_flWrap;

	for (int i = 0; i < 4; i++)
	{
		m_flActiveColor[i] = other.m_flActiveColor[i];
		m_flInactiveColor[i] = other.m_flInactiveColor[i];
	}
}

/*
=======================================
CGUIElementCaption::~CGUIElementCaption
=======================================
*/
CGUIElementCaption::~CGUIElementCaption()
{
	free(m_pszText);

	for (int i = 0; i < m_iParamCount; i++)
		free(m_ppParams[i]);

	free(m_ppParams);
}

/*
==============================
CGUIElementCaption::Initialize
==============================
*/
int CGUIElementCaption::Initialize( void )
{
	m_flScaleX = 1;
	m_flScaleY = 1;
	m_flWrap = -1;

	m_flActiveColor[0] = 1;
	m_flActiveColor[1] = 0.88;
	m_flActiveColor[2] = 0;
	m_flActiveColor[3] = 1;

	m_flInactiveColor[0] = 0.72;
	m_flInactiveColor[1] = 0.32;
	m_flInactiveColor[2] = 0;
	m_flInactiveColor[3] = 1;

	CGUIParser* pParser = m_pScreen->GetGUI()->GetParser();
	char* pToken;

	while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
	{
		if (!strcmp(pToken, "TEXT"))
		{
			free(m_pszText);
			m_pszText = Jade_CloneString(pParser->GetToken());
			m_fText = 1;
		}
		else if (!strcmp(pToken, "PARAMS"))
		{
			while ((pToken = pParser->GetToken()) != 0 && strcmp(pToken, "END"))
				AddParameter(pToken);
		}
		else if (!strcmp(pToken, "SCALE"))
		{
			m_flScaleX = atof(pParser->GetToken());
			m_flScaleY = atof(pParser->GetToken());
		}
		else if (!strcmp(pToken, "COLORS"))
		{
			pParser->GetVector(&m_flActiveColor[0], &m_flActiveColor[1], &m_flActiveColor[2], &m_flActiveColor[3]);
			pParser->GetVector(&m_flInactiveColor[0], &m_flInactiveColor[1], &m_flInactiveColor[2], &m_flInactiveColor[3]);
		}
		else if (!strcmp(pToken, "WRAP"))
			m_flWrap = atof(pParser->GetToken());
	}

	m_fInitialized = 1;
	return 1;
}

/*
================================
CGUIElementCaption::AddParameter
================================
*/
void CGUIElementCaption::AddParameter( const char* pName )
{
	m_ppParams = (char**)realloc(m_ppParams, (m_iParamCount + 1) * sizeof(char*));
	m_ppParams[m_iParamCount++] = Jade_CloneString(pName);
}

/*
========================
CGUIElementCaption::Draw
========================
*/
void CGUIElementCaption::Draw( int fFocused, int x, int y )
{
	if (!m_fText || !GUI_LoadCaptionFont())
		return;

	CGUI* pGUI = m_pScreen->GetGUI();
	const float* pColor = fFocused ? m_flActiveColor : m_flInactiveColor;
	float alpha = pColor[3] * pGUI->GetAlpha();

	pGUI->PrepareTexturedDraw(pColor[0], pColor[1], pColor[2]);

	const char* pText = m_pszText;
	char szText[GUI_CAPTION_LENGTH];

	if (m_iParamCount && FormatText(szText, sizeof(szText)))
		pText = szText;

	DrawText(pText, x, y, pColor, alpha);
}

#if HLGBX_DEBUG
/*
==================
GUI_DrawBuildLabel
==================
*/
void GUI_DrawBuildLabel( CGUIScreen* pScreen, int centerX, int y )
{
	if (!GUI_LoadCaptionFont())
		return;

	static const char label[] = "HLGBX"
#ifdef __DATE__
		"   " __DATE__
#ifdef __TIME__
		" " __TIME__
#endif
#endif
		;
	static const float color[] = { 1, 1, 1 };

	CGUIElementCaption caption(pScreen);
	caption.m_flScaleX = caption.m_flScaleY = 0.75f;
	caption.m_flWrap = -1;

	int width = 0;
	for (const char* p = label; *p; ++p)
	{
		int index = GUI_CaptionGlyphIndex((unsigned char)*p);

		width += (int)(g_pGUICaptionFont->glyphs[index].width * caption.m_flScaleX);
	}

	caption.DrawText(label, centerX - width / 2, y, color, 1);
}
#endif

/*
==============================
CGUIElementCaption::FormatText
==============================
*/
int CGUIElementCaption::FormatText( char* pText, int size )
{
	CGUIVariableManager* pVariables = m_pScreen->GetGUI()->GetVariableManager();
	const char* pTemplate = m_pszText;
	int n = 0;

	pText[0] = 0;

	for (int i = 0; i < m_iParamCount; i++)
	{
		CGUIVariable* pVariable = pVariables->GetVariable(m_ppParams[i]);
		const char* pFormat = strchr(pTemplate, '%');

		while (pFormat && pFormat[1] == '%')
			pFormat = strchr(pFormat + 2, '%');

		if (!pFormat || !pVariable)
			return 0;

		int fFloat = pVariable->IsType("Float");

		if (!fFloat && !pVariable->IsType("String"))
			return 0;

		const char* pEnd = strchr(pFormat, fFloat ? 'f' : 's');
		char szFormat[GUI_CAPTION_LENGTH];

		if (!pEnd || pEnd + 1 - pTemplate >= (int)sizeof(szFormat))
			return 0;

		memcpy(szFormat, pTemplate, pEnd + 1 - pTemplate);
		szFormat[pEnd + 1 - pTemplate] = 0;

		if (fFloat)
			n += snprintf(pText + n, size - n, szFormat, ((CGUIFloatVariable*)pVariable)->GetValue());
		else
			n += snprintf(pText + n, size - n, szFormat, ((CGUIStringVariable*)pVariable)->GetValue());

		if (n >= size)
			return 1;

		pTemplate = pEnd + 1;
	}

	snprintf(pText + n, size - n, pTemplate);
	return 1;
}

/*
============================
CGUIElementCaption::WrapWord
============================
*/
int CGUIElementCaption::WrapWord( const char* pText, int x )
{
	if (m_flWrap <= 0)
		return 0;

	while (isgraph((unsigned char)*pText))
	{
		if (x > m_flWrap)
			return 1;

		if (*pText == '\\')
			break;

		int index = GUI_CaptionGlyphIndex((unsigned char)*pText++);
		x += (int)(g_pGUICaptionFont->glyphs[index].width * m_flScaleX);
	}

	return 0;
}

/*
============================
CGUIElementCaption::DrawText
============================
*/
void CGUIElementCaption::DrawText( const char* pText, int x, int y, const float* pColor, float alpha )
{
	CGUI* pGUI = m_pScreen->GetGUI();

	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glTexEnvf(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glEnable(GL_ALPHA_TEST);
	glDisable(GL_DEPTH_TEST);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	GL_DisableMultitexture();

	int left = x;
	int lineHeight = 5 + (int)(g_pGUICaptionFont->rowHeight * m_flScaleY);

	while (*pText)
	{
		if (x != left && WrapWord(pText, x))
		{
			x = left;
			y += lineHeight;
		}

		const GUICaptionIcon* pIcon = 0;

		if (*pText == '\\')
		{
			for (unsigned int i = 0; i < sizeof(g_GUICaptionIcons) / sizeof(g_GUICaptionIcons[0]); i++)
			{
				const GUICaptionIcon &icon = g_GUICaptionIcons[i];

				if (!strncasecmp(pText + 1, icon.pName, strlen(icon.pName)))
				{
					pIcon = &icon;
					break;
				}
			}
		}

		if (pIcon)
		{
			if (pIcon->width && m_flWrap != -1 && x != left && x + pIcon->width > m_flWrap)
			{
				x = left;
				y += lineHeight;
				continue;
			}
			else
			{
				pText += 1 + strlen(pIcon->pName);

				if (!pIcon->width)
				{
					x = left;
					y += lineHeight;
					continue;
				}

				unsigned int texture = pGUI->GetTexture("buttons.psi");
				float width = pGUI->GetTextureWidth("buttons.psi");
				float height = pGUI->GetTextureHeight("buttons.psi");

				pGUI->BindTexture(texture);
				glColor4f(1, 1, 1, 1);

				glBegin(GL_TRIANGLE_FAN);
				glTexCoord2f(pIcon->left / width, pIcon->top / height);
				glVertex2f(x, y);
				glTexCoord2f(pIcon->right / width, pIcon->top / height);
				glVertex2f(x + pIcon->width * m_flScaleX, y);
				glTexCoord2f(pIcon->right / width, pIcon->bottom / height);
				glVertex2f(x + pIcon->width * m_flScaleX, y + pIcon->height * m_flScaleY);
				glTexCoord2f(pIcon->left / width, pIcon->bottom / height);
				glVertex2f(x, y + pIcon->height * m_flScaleY);
				glEnd();
				x += pIcon->width;
				continue;
			}
		}

		glColor4f(0, 0, 0, alpha);
		DrawGlyph(*pText, x + 2, y + 2);
		glColor4f(pColor[0], pColor[1], pColor[2], alpha);
		x += DrawGlyph(*pText++, x, y);
	}
}

/*
=============================
CGUIElementCaption::DrawGlyph
=============================
*/
int CGUIElementCaption::DrawGlyph( unsigned char ch, int x, int y )
{
	int index = GUI_CaptionGlyphIndex(ch);
	const GUIFontGlyph &glyph = g_pGUICaptionFont->glyphs[index];
	int height = g_pGUICaptionFont->rowHeight;
	float width = glyph.width;
	float s = glyph.x / (float)GUI_FONT_WIDTH;
	float t = glyph.y * g_flGUICaptionFontInvHeight;
	float s2 = s + width / GUI_FONT_WIDTH;
	float t2 = t + height * g_flGUICaptionFontInvHeight;

	if (ch == 'm' || ch == 'n' || ch == 'o' || ch == 'k' || ch == 'x')
	{
		height *= 0.9f;
		t2 = t + (t2 - t) * 0.9f;
	}

	if (ch == 'y' || ch == 'p')
	{
		height *= 0.95f;
		t2 = t + (t2 - t) * 0.95f;
	}

	GL_Bind(g_iGUICaptionFontTexture);

	glBegin(GL_TRIANGLE_FAN);
	glTexCoord2f(s, t);
	glVertex2f(x, y);
	glTexCoord2f(s2, t);
	glVertex2f(x + width * m_flScaleX, y);
	glTexCoord2f(s2, t2);
	glVertex2f(x + width * m_flScaleX, y + height * m_flScaleY);
	glTexCoord2f(s, t2);
	glVertex2f(x, y + height * m_flScaleY);
	glEnd();

	return width * m_flScaleX;
}
