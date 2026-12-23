#ifndef XTOOLKIT_H
#define XTOOLKIT_H
// SPIKE: APL/IBM/LIN still name the OS.  These name the native UI toolkit, and are all 0 on Qt.
#ifndef TOOLKIT_QT
#define TOOLKIT_QT 0
#endif
#define UI_APL (APL && !TOOLKIT_QT)
#define UI_IBM (IBM && !TOOLKIT_QT)
#define UI_LIN (LIN && !TOOLKIT_QT)

#ifdef __cplusplus
#include <math.h>
// Device pixels per logical pixel of the window being drawn.  Rounds edges, so neighbours still meet.
inline float gGLScale = 1.0f;
inline unsigned gGLDefaultFBO = 0;
inline int GLPX(int v) { return (int) floorf(v * gGLScale + 0.5f); }
#define GL_SCISSOR_PX(x,y,w,h)	glScissor (GLPX(x), GLPX(y), GLPX((x)+(w)) - GLPX(x), GLPX((y)+(h)) - GLPX(y))
#define GL_VIEWPORT_PX(x,y,w,h)	glViewport(GLPX(x), GLPX(y), GLPX((x)+(w)) - GLPX(x), GLPX((y)+(h)) - GLPX(y))
#endif
#endif
