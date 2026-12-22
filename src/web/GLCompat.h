#ifndef _GL_COMPAT_H_
#define _GL_COMPAT_H_

//CarWorld draws with OpenGL 1.x (glBegin/glEnd, matrix stacks, fixed function
//lighting). Browsers only offer WebGL, which has none of that. GLCompat.cpp
//implements the subset of OpenGL 1.x that CarWorld uses on top of WebGL 2.
//
//Include this after SDL_opengl.h, which declares the OpenGL 1.x functions.

#ifdef __EMSCRIPTEN__

#include <SDL3/SDL_opengl.h>

#define CARWORLD_GL_COMPAT 1

//these functions also exist in WebGL, but need to be intercepted
//because they affect the emulated state or the pending geometry:
#define glEnable		glcEnable
#define glDisable		glcDisable
#define glClear			glcClear
#define glBindTexture	glcBindTexture
#define glTexImage2D	glcTexImage2D
#define glGetFloatv		glcGetFloatv
#define glBlendFunc		glcBlendFunc
#define glStencilFunc	glcStencilFunc
#define glStencilOp		glcStencilOp
#define glViewport		glcViewport
#define glLineWidth		glcLineWidth
#define glHint			glcHint
#define glFinish		glcFinish

void glcEnable(GLenum cap);
void glcDisable(GLenum cap);
void glcClear(GLbitfield mask);
void glcBindTexture(GLenum target, GLuint texture);
void glcTexImage2D(GLenum target, GLint level, GLint internal_format,
	GLsizei width, GLsizei height, GLint border,
	GLenum format, GLenum type, const void *pixels);
void glcGetFloatv(GLenum name, GLfloat *params);
void glcBlendFunc(GLenum sfactor, GLenum dfactor);
void glcStencilFunc(GLenum func, GLint ref, GLuint mask);
void glcStencilOp(GLenum fail, GLenum zfail, GLenum zpass);
void glcViewport(GLint x, GLint y, GLsizei width, GLsizei height);
void glcLineWidth(GLfloat width);
void glcHint(GLenum target, GLenum mode);
void glcFinish();

//GLU:
void gluPerspective(GLdouble fovy, GLdouble aspect, GLdouble z_near, GLdouble z_far);
void gluLookAt(
	GLdouble eye_x, GLdouble eye_y, GLdouble eye_z,
	GLdouble center_x, GLdouble center_y, GLdouble center_z,
	GLdouble up_x, GLdouble up_y, GLdouble up_z);

//send the pending geometry to WebGL, to be called at the end of a frame
void glcFlush();

//replaces glBitmap: draw a line of text at the current raster position.
//The font has 8x13 glyphs for characters 32 to 126, bottom row first.
//Each font pixel covers scale x scale screen pixels.
void glcDrawText(const GLubyte font[][13], const char *text, int advance, int scale);

#endif //__EMSCRIPTEN__

#endif //_GL_COMPAT_H_
