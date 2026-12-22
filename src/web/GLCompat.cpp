//OpenGL 1.x subset on top of WebGL 2, see GLCompat.h
//
//glBegin/glEnd geometry is accumulated as triangles and sent to WebGL in one
//draw call whenever a piece of state that affects it is about to change.
//
//Only what CarWorld needs is implemented. In particular lighting assumes one
//white directional light, and materials that follow glColor.

#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>

#include <math.h>
#include <stddef.h>
#include <string.h>
#include <iostream>
#include <vector>

//Declares the glc* functions. Its macros would redirect our own calls to
//WebGL back to us, so remove them.
#include "GLCompat.h"
#undef glEnable
#undef glDisable
#undef glClear
#undef glBindTexture
#undef glTexImage2D
#undef glGetFloatv
#undef glBlendFunc
#undef glStencilFunc
#undef glStencilOp
#undef glViewport
#undef glLineWidth
#undef glHint
#undef glFinish

using namespace std;

namespace
{

//column major, like OpenGL
struct Matrix
{
	GLfloat m[16];
};

const Matrix Identity = {{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1}};

Matrix operator*(const Matrix &A, const Matrix &B)
{
	Matrix R;
	for (int col=0 ; col<4 ; col++)
		for (int row=0 ; row<4 ; row++)
		{
			GLfloat sum = 0;
			for (int k=0 ; k<4 ; k++)
				sum += A.m[4*k+row]*B.m[4*col+k];
			R.m[4*col+row] = sum;
		}
	return R;
}

void Transform(const Matrix &M, const GLfloat in[4], GLfloat out[4])
{
	for (int row=0 ; row<4 ; row++)
		out[row] = M.m[row]*in[0] + M.m[4+row]*in[1] + M.m[8+row]*in[2] + M.m[12+row]*in[3];
}

//inverse transpose of the upper left 3x3 part
void NormalMatrix(const Matrix &M, GLfloat out[9])
{
	const GLfloat *a = M.m, *b = M.m+4, *c = M.m+8;
	const GLfloat cofactors[9] = {
		b[1]*c[2]-b[2]*c[1], b[2]*c[0]-b[0]*c[2], b[0]*c[1]-b[1]*c[0],
		c[1]*a[2]-c[2]*a[1], c[2]*a[0]-c[0]*a[2], c[0]*a[1]-c[1]*a[0],
		a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]
	};
	GLfloat det = a[0]*cofactors[0] + a[1]*cofactors[1] + a[2]*cofactors[2];
	for (int i=0 ; i<9 ; i++)
		out[i] = det!=0 ? cofactors[i]/det : cofactors[i];
}

struct Vertex
{
	GLfloat Position[4];
	GLfloat Normal[3];
	GLfloat TexCoord[2];
	GLfloat Color[4];
};

enum TextureUse {NO_TEXTURE=0, MODULATE=1, DECAL=2, TEXT=3};

const char *VertexShader =
	"#version 300 es\n"
	"precision highp float;\n"
	"layout(location=0) in vec4 aPosition;\n"
	"layout(location=1) in vec3 aNormal;\n"
	"layout(location=2) in vec2 aTexCoord;\n"
	"layout(location=3) in vec4 aColor;\n"
	"uniform mat4 uModelView;\n"
	"uniform mat4 uProjection;\n"
	"uniform mat3 uNormalMatrix;\n"
	"uniform vec3 uLightDirection;\n"
	"uniform bool uLighting;\n"
	"out vec2 vTexCoord;\n"
	"out vec4 vColor;\n"
	"void main()\n"
	"{\n"
	"	gl_Position = uProjection*(uModelView*aPosition);\n"
	"	vTexCoord = aTexCoord;\n"
	"	vec3 color = aColor.rgb;\n"
	"	if (uLighting)\n" //0.2 is the default OpenGL ambient light
	"		color *= 0.2 + max(dot(uNormalMatrix*aNormal, uLightDirection), 0.0);\n"
	"	vColor = clamp(vec4(color, aColor.a), 0.0, 1.0);\n"
	"}\n";

const char *FragmentShader =
	"#version 300 es\n"
	"precision highp float;\n"
	"in vec2 vTexCoord;\n"
	"in vec4 vColor;\n"
	"uniform sampler2D uTexture;\n"
	"uniform int uTextureUse;\n"
	"out vec4 oColor;\n"
	"void main()\n"
	"{\n"
	"	oColor = vColor;\n"
	"	if (uTextureUse==0) return;\n"
	"	vec4 texel = texture(uTexture, vTexCoord);\n"
	"	if (uTextureUse==1)\n"
	"		oColor = vColor*texel;\n"
	"	else if (uTextureUse==2)\n"
	"		oColor.rgb = mix(vColor.rgb, texel.rgb, texel.a);\n"
	"	else if (texel.a<0.5)\n"
	"		discard;\n"
	"}\n";

GLuint CompileShader(GLenum type, const char *source)
{
	GLuint shader = glCreateShader(type);
	glShaderSource(shader, 1, &source, NULL);
	glCompileShader(shader);
	GLint ok = 0;
	glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (!ok)
	{
		char log[1024] = "";
		glGetShaderInfoLog(shader, sizeof(log), NULL, log);
		cerr << "shader compilation failed: " << log << endl;
	}
	return shader;
}

struct Emulator
{
//WebGL objects
	GLuint Program;
	GLuint VertexBuffer;
	GLuint FontTexture;
	GLint uModelView, uProjection, uNormalMatrix;
	GLint uLightDirection, uLighting, uTextureUse;
//emulated state
	vector<Matrix> ModelView;
	vector<Matrix> Projection;
	vector<Matrix> *CurrentStack;
	Vertex Current; //color, normal and texture coordinates of the next vertex
	GLfloat LightDirection[3]; //in eye coordinates
	bool Lighting;
	bool Texturing;
	bool CullFace;
	GLuint BoundTexture;
	TextureUse TextureMode;
	GLfloat LineWidth;
	GLint Viewport[4];
	GLfloat RasterPosition[2]; //in pixels
	GLfloat RasterColor[4];
//geometry
	GLenum PrimitiveType;
	vector<Vertex> Primitive; //between glBegin and glEnd
	vector<Vertex> Batch; //triangles waiting to be drawn

	Emulator() :
		Program(0),
		VertexBuffer(0),
		FontTexture(0),
		ModelView(1, Identity),
		Projection(1, Identity),
		CurrentStack(&ModelView),
		Current(),
		LightDirection{0,0,1},
		Lighting(false),
		Texturing(false),
		CullFace(false),
		BoundTexture(0),
		TextureMode(MODULATE),
		LineWidth(1),
		Viewport{0,0,1,1},
		RasterPosition{0,0},
		RasterColor{1,1,1,1},
		PrimitiveType(GL_TRIANGLES)
	{
		Current.Position[3] = 1;
		Current.Normal[2] = 1;
		for (int i=0 ; i<4 ; i++)
			Current.Color[i] = 1;
	}

	void Init()
	{
		Program = glCreateProgram();
		glAttachShader(Program, CompileShader(GL_VERTEX_SHADER, VertexShader));
		glAttachShader(Program, CompileShader(GL_FRAGMENT_SHADER, FragmentShader));
		glLinkProgram(Program);
		glUseProgram(Program);
		uModelView = glGetUniformLocation(Program, "uModelView");
		uProjection = glGetUniformLocation(Program, "uProjection");
		uNormalMatrix = glGetUniformLocation(Program, "uNormalMatrix");
		uLightDirection = glGetUniformLocation(Program, "uLightDirection");
		uLighting = glGetUniformLocation(Program, "uLighting");
		uTextureUse = glGetUniformLocation(Program, "uTextureUse");

		//the program, buffer and vertex layout stay bound for good
		GLuint vertex_array;
		glGenVertexArrays(1, &vertex_array);
		glBindVertexArray(vertex_array);
		glGenBuffers(1, &VertexBuffer);
		glBindBuffer(GL_ARRAY_BUFFER, VertexBuffer);
		const int sizes[4] = {4,3,2,4};
		const size_t offsets[4] = {
			offsetof(Vertex,Position), offsetof(Vertex,Normal),
			offsetof(Vertex,TexCoord), offsetof(Vertex,Color)
		};
		for (int i=0 ; i<4 ; i++)
		{
			glEnableVertexAttribArray(i);
			glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE,
				sizeof(Vertex), (const void*)offsets[i]);
		}
	}

	void Draw(const vector<Vertex> &vertexes, const Matrix &model_view,
		const Matrix &projection, bool lighting, TextureUse texture_use)
	{
		if (vertexes.empty())
			return;
		if (Program==0)
			Init();
		GLfloat normal_matrix[9];
		NormalMatrix(model_view, normal_matrix);
		glUniformMatrix4fv(uModelView, 1, GL_FALSE, model_view.m);
		glUniformMatrix4fv(uProjection, 1, GL_FALSE, projection.m);
		glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, normal_matrix);
		glUniform3fv(uLightDirection, 1, LightDirection);
		glUniform1i(uLighting, lighting);
		glUniform1i(uTextureUse, texture_use);
		glBufferData(GL_ARRAY_BUFFER, vertexes.size()*sizeof(Vertex), &vertexes[0], GL_STREAM_DRAW);
		glDrawArrays(GL_TRIANGLES, 0, GLsizei(vertexes.size()));
	}

	void Flush()
	{
		if (Batch.empty())
			return;
		Draw(Batch, ModelView.back(), Projection.back(), Lighting,
			(Texturing && BoundTexture!=0) ? TextureMode : NO_TEXTURE);
		Batch.clear();
	}

	//draw triangles whose positions are already in clip coordinates
	void DrawOverlay(const vector<Vertex> &vertexes, TextureUse texture_use)
	{
		Flush();
		if (CullFace)
			glDisable(GL_CULL_FACE);
		Draw(vertexes, Identity, Identity, false, texture_use);
		if (CullFace)
			glEnable(GL_CULL_FACE);
	}

	void MultMatrix(const Matrix &M)
	{
		Flush();
		CurrentStack->back() = CurrentStack->back()*M;
	}

	void ToClip(const GLfloat in[4], GLfloat out[4])
	{
		GLfloat eye[4];
		Transform(ModelView.back(), in, eye);
		Transform(Projection.back(), eye, out);
	}

	//Browsers draw all lines one pixel wide, so make lines out of triangles.
	//The lines are not clipped to the near plane: only use this for 2D.
	void AddLine(vector<Vertex> &out, const Vertex &A, const Vertex &B)
	{
		Vertex Ends[2] = {A,B};
		for (int i=0 ; i<2 ; i++)
		{
			GLfloat clip[4];
			ToClip(Ends[i].Position, clip);
			for (int j=0 ; j<3 ; j++)
				Ends[i].Position[j] = clip[j]/clip[3];
			Ends[i].Position[3] = 1;
		}
		GLfloat dx = (Ends[1].Position[0]-Ends[0].Position[0])*Viewport[2];
		GLfloat dy = (Ends[1].Position[1]-Ends[0].Position[1])*Viewport[3];
		GLfloat length = sqrtf(dx*dx+dy*dy);
		if (length==0)
			return;
		//half the line width, perpendicular to the line
		GLfloat ox = -dy/length*LineWidth/Viewport[2];
		GLfloat oy = dx/length*LineWidth/Viewport[3];
		const int end[6] = {0,0,1,1,0,1};
		const int side[6] = {-1,1,-1,-1,1,1};
		for (int i=0 ; i<6 ; i++)
		{
			Vertex V = Ends[end[i]];
			V.Position[0] += side[i]*ox;
			V.Position[1] += side[i]*oy;
			out.push_back(V);
		}
	}

	void AddTriangle(int a, int b, int c)
	{
		Batch.push_back(Primitive[a]);
		Batch.push_back(Primitive[b]);
		Batch.push_back(Primitive[c]);
	}

	void EndPrimitive()
	{
		const int n = int(Primitive.size());
		vector<Vertex> lines;
		switch (PrimitiveType)
		{
		case GL_TRIANGLES:
			for (int i=0 ; i+2<n ; i+=3)
				AddTriangle(i,i+1,i+2);
			break;
		case GL_QUADS:
			for (int i=0 ; i+3<n ; i+=4)
			{
				AddTriangle(i,i+1,i+2);
				AddTriangle(i,i+2,i+3);
			}
			break;
		case GL_POLYGON:
			for (int i=1 ; i+1<n ; i++)
				AddTriangle(0,i,i+1);
			break;
		case GL_LINES:
			for (int i=0 ; i+1<n ; i+=2)
				AddLine(lines, Primitive[i], Primitive[i+1]);
			break;
		case GL_LINE_STRIP:
			for (int i=0 ; i+1<n ; i++)
				AddLine(lines, Primitive[i], Primitive[i+1]);
			break;
		default:
			cerr << "glBegin: unsupported primitive type " << PrimitiveType << endl;
		}
		if (!lines.empty())
			DrawOverlay(lines, NO_TEXTURE);
		Primitive.clear();
	}

	void SetCapability(GLenum cap, bool value)
	{
		Flush();
		switch (cap)
		{
		case GL_LIGHTING:
			Lighting = value;
			break;
		case GL_TEXTURE_2D:
			Texturing = value;
			break;
		//always in effect, and irrelevant when there is no lighting:
		case GL_LIGHT0:
		case GL_COLOR_MATERIAL:
		//CarWorld never enables it:
		case GL_NORMALIZE:
			break;
		case GL_CULL_FACE:
			CullFace = value;
			//fall through
		default:
			if (value)
				glEnable(cap);
			else
				glDisable(cap);
		}
	}

	void MakeFontTexture(const GLubyte font[][13])
	{
		//one row of glyphs, 8 pixels wide each
		const int width = 96*8;
		vector<GLubyte> pixels(width*13*4, 0);
		for (int glyph=0 ; glyph<95 ; glyph++)
			for (int y=0 ; y<13 ; y++)
				for (int x=0 ; x<8 ; x++)
					if (font[glyph][y] & (0x80>>x))
						pixels[(y*width + glyph*8 + x)*4 + 3] = 255;
		glGenTextures(1, &FontTexture);
		glBindTexture(GL_TEXTURE_2D, FontTexture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, 13, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels[0]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	}
};

Emulator GL;

} //namespace

void glcFlush()
{
	GL.Flush();
}

void glcDrawText(const GLubyte font[][13], const char *text, int advance, int scale)
{
	GL.Flush();
	if (GL.FontTexture==0)
		GL.MakeFontTexture(font);
	else
		glBindTexture(GL_TEXTURE_2D, GL.FontTexture);

	vector<Vertex> vertexes;
	GLfloat left = floorf(GL.RasterPosition[0]);
	GLfloat bottom = floorf(GL.RasterPosition[1]);
	for (const char *c=text ; *c!='\0' ; c++)
	{
		if (*c<32 || *c>126)
			continue;
		if (*c!=' ')
		{
			int glyph = *c-32;
			const int corners[6][2] = {{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
			for (int i=0 ; i<6 ; i++)
			{
				Vertex V = Vertex();
				V.Position[0] = 2*(left + corners[i][0]*8*scale)/GL.Viewport[2] - 1;
				V.Position[1] = 2*(bottom + corners[i][1]*13*scale)/GL.Viewport[3] - 1;
				V.Position[3] = 1;
				V.TexCoord[0] = (glyph+corners[i][0])/96.f;
				V.TexCoord[1] = GLfloat(corners[i][1]);
				memcpy(V.Color, GL.RasterColor, sizeof(V.Color));
				vertexes.push_back(V);
			}
		}
		left += advance*scale;
	}
	GL.DrawOverlay(vertexes, TEXT);
	glBindTexture(GL_TEXTURE_2D, GL.BoundTexture);
}

//functions that also exist in WebGL:

void glcEnable(GLenum cap) {GL.SetCapability(cap, true);}
void glcDisable(GLenum cap) {GL.SetCapability(cap, false);}

void glcClear(GLbitfield mask)
{
	GL.Flush();
	glClear(mask);
}

void glcBindTexture(GLenum target, GLuint texture)
{
	if (texture!=GL.BoundTexture)
		GL.Flush();
	GL.BoundTexture = texture;
	glBindTexture(target, texture);
}

void glcTexImage2D(GLenum target, GLint level, GLint internal_format,
	GLsizei width, GLsizei height, GLint border,
	GLenum format, GLenum type, const void *pixels)
{
	GL.Flush();
	glTexImage2D(target, level, internal_format, width, height, border, format, type, pixels);
	glGenerateMipmap(target);
}

void glcGetFloatv(GLenum name, GLfloat *params)
{
	if (name==GL_MODELVIEW_MATRIX)
		memcpy(params, GL.ModelView.back().m, sizeof(Matrix));
	else if (name==GL_PROJECTION_MATRIX)
		memcpy(params, GL.Projection.back().m, sizeof(Matrix));
	else
		glGetFloatv(name, params);
}

void glcBlendFunc(GLenum sfactor, GLenum dfactor)
{
	GL.Flush();
	glBlendFunc(sfactor, dfactor);
}

void glcStencilFunc(GLenum func, GLint ref, GLuint mask)
{
	GL.Flush();
	glStencilFunc(func, ref, mask);
}

void glcStencilOp(GLenum fail, GLenum zfail, GLenum zpass)
{
	GL.Flush();
	glStencilOp(fail, zfail, zpass);
}

void glcViewport(GLint x, GLint y, GLsizei width, GLsizei height)
{
	GL.Flush();
	GL.Viewport[0] = x;
	GL.Viewport[1] = y;
	GL.Viewport[2] = width;
	GL.Viewport[3] = height;
	glViewport(x, y, width, height);
}

void glcLineWidth(GLfloat width) {GL.LineWidth = width;}

void glcHint(GLenum, GLenum) {}

void glcFinish()
{
	GL.Flush();
	glFinish();
}

//functions that do not exist in WebGL:

extern "C"
{

void glBegin(GLenum mode) {GL.PrimitiveType = mode;}
void glEnd() {GL.EndPrimitive();}

void glVertex3fv(const GLfloat *v)
{
	memcpy(GL.Current.Position, v, 3*sizeof(GLfloat));
	GL.Primitive.push_back(GL.Current);
}

void glVertex2fv(const GLfloat *v)
{
	const GLfloat v3[3] = {v[0], v[1], 0};
	glVertex3fv(v3);
}

void glNormal3fv(const GLfloat *v) {memcpy(GL.Current.Normal, v, 3*sizeof(GLfloat));}
void glTexCoord2fv(const GLfloat *v) {memcpy(GL.Current.TexCoord, v, 2*sizeof(GLfloat));}

void glColor4f(GLfloat r, GLfloat g, GLfloat b, GLfloat a)
{
	const GLfloat color[4] = {r,g,b,a};
	memcpy(GL.Current.Color, color, sizeof(color));
}

void glColor3f(GLfloat r, GLfloat g, GLfloat b) {glColor4f(r,g,b,1);}

void glMatrixMode(GLenum mode)
{
	GL.CurrentStack = (mode==GL_PROJECTION) ? &GL.Projection : &GL.ModelView;
}

void glPushMatrix()
{
	const Matrix top = GL.CurrentStack->back();
	GL.CurrentStack->push_back(top);
}

void glPopMatrix()
{
	GL.Flush();
	if (GL.CurrentStack->size()>1)
		GL.CurrentStack->pop_back();
}

void glLoadIdentity()
{
	GL.Flush();
	GL.CurrentStack->back() = Identity;
}

void glMultMatrixf(const GLfloat *m)
{
	Matrix M;
	memcpy(M.m, m, sizeof(M.m));
	GL.MultMatrix(M);
}

void glTranslatef(GLfloat x, GLfloat y, GLfloat z)
{
	Matrix M = Identity;
	M.m[12] = x;
	M.m[13] = y;
	M.m[14] = z;
	GL.MultMatrix(M);
}

void glScalef(GLfloat x, GLfloat y, GLfloat z)
{
	Matrix M = Identity;
	M.m[0] = x;
	M.m[5] = y;
	M.m[10] = z;
	GL.MultMatrix(M);
}

void glRotatef(GLfloat angle, GLfloat x, GLfloat y, GLfloat z)
{
	GLfloat length = sqrtf(x*x+y*y+z*z);
	if (length==0)
		return;
	x /= length;
	y /= length;
	z /= length;
	GLfloat radians = angle*GLfloat(M_PI)/180;
	GLfloat c = cosf(radians), s = sinf(radians), t = 1-c;
	const Matrix M = {{
		t*x*x+c,	t*x*y+s*z,	t*x*z-s*y,	0,
		t*x*y-s*z,	t*y*y+c,	t*y*z+s*x,	0,
		t*x*z+s*y,	t*y*z-s*x,	t*z*z+c,	0,
		0,			0,			0,			1
	}};
	GL.MultMatrix(M);
}

void glOrtho(GLdouble left, GLdouble right, GLdouble bottom, GLdouble top,
	GLdouble z_near, GLdouble z_far)
{
	Matrix M = Identity;
	M.m[0] = GLfloat(2/(right-left));
	M.m[5] = GLfloat(2/(top-bottom));
	M.m[10] = GLfloat(-2/(z_far-z_near));
	M.m[12] = GLfloat(-(right+left)/(right-left));
	M.m[13] = GLfloat(-(top+bottom)/(top-bottom));
	M.m[14] = GLfloat(-(z_far+z_near)/(z_far-z_near));
	GL.MultMatrix(M);
}

void glLightfv(GLenum light, GLenum name, const GLfloat *params)
{
	if (light!=GL_LIGHT0 || name!=GL_POSITION)
		return;
	GL.Flush();
	//the light is placed using the current modelview matrix
	GLfloat eye[4];
	Transform(GL.ModelView.back(), params, eye);
	GLfloat length = sqrtf(eye[0]*eye[0]+eye[1]*eye[1]+eye[2]*eye[2]);
	for (int i=0 ; i<3 ; i++)
		GL.LightDirection[i] = length>0 ? eye[i]/length : 0;
}

void glTexEnvf(GLenum, GLenum name, GLfloat value)
{
	if (name!=GL_TEXTURE_ENV_MODE)
		return;
	GL.Flush();
	GL.TextureMode = (value==GL_DECAL) ? DECAL : MODULATE;
}

void glRasterPos3f(GLfloat x, GLfloat y, GLfloat z)
{
	const GLfloat position[4] = {x,y,z,1};
	GLfloat clip[4];
	GL.ToClip(position, clip);
	for (int i=0 ; i<2 ; i++)
		GL.RasterPosition[i] = (clip[i]/clip[3]+1)*0.5f*GL.Viewport[2+i];
	memcpy(GL.RasterColor, GL.Current.Color, sizeof(GL.RasterColor));
}

void glRasterPos2f(GLfloat x, GLfloat y) {glRasterPos3f(x,y,0);}

void glClearDepth(GLdouble depth) {glClearDepthf(GLfloat(depth));}

//These set what the shader already does.
void glColorMaterial(GLenum, GLenum) {}
void glLightModelf(GLenum, GLfloat) {}

//The only attributes CarWorld pushes are ones it does not change.
void glPushAttrib(GLbitfield) {}
void glPopAttrib() {}

//There are no display lists. CarWorld only uses the handles that are not zero,
//and without glGenLists() there are none.
void glCallList(GLuint) {}
void glDeleteLists(GLuint, GLsizei) {}

} //extern "C"

//GLU:

void gluPerspective(GLdouble fovy, GLdouble aspect, GLdouble z_near, GLdouble z_far)
{
	GLdouble f = 1/tan(fovy*M_PI/360);
	Matrix M = {{0}};
	M.m[0] = GLfloat(f/aspect);
	M.m[5] = GLfloat(f);
	M.m[10] = GLfloat((z_far+z_near)/(z_near-z_far));
	M.m[11] = -1;
	M.m[14] = GLfloat(2*z_far*z_near/(z_near-z_far));
	GL.MultMatrix(M);
}

static void Normalize(GLdouble v[3])
{
	GLdouble length = sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
	if (length>0)
		for (int i=0 ; i<3 ; i++)
			v[i] /= length;
}

static void Cross(const GLdouble a[3], const GLdouble b[3], GLdouble out[3])
{
	out[0] = a[1]*b[2]-a[2]*b[1];
	out[1] = a[2]*b[0]-a[0]*b[2];
	out[2] = a[0]*b[1]-a[1]*b[0];
}

void gluLookAt(
	GLdouble eye_x, GLdouble eye_y, GLdouble eye_z,
	GLdouble center_x, GLdouble center_y, GLdouble center_z,
	GLdouble up_x, GLdouble up_y, GLdouble up_z)
{
	GLdouble forward[3] = {center_x-eye_x, center_y-eye_y, center_z-eye_z};
	GLdouble up[3] = {up_x, up_y, up_z};
	GLdouble side[3];
	Normalize(forward);
	Cross(forward, up, side);
	Normalize(side);
	Cross(side, forward, up);

	Matrix M = Identity;
	for (int i=0 ; i<3 ; i++)
	{
		M.m[4*i] = GLfloat(side[i]);
		M.m[4*i+1] = GLfloat(up[i]);
		M.m[4*i+2] = GLfloat(-forward[i]);
	}
	GL.MultMatrix(M);
	glTranslatef(GLfloat(-eye_x), GLfloat(-eye_y), GLfloat(-eye_z));
}
