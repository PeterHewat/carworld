
#ifndef _H_MAIN_H_
#define _H_MAIN_H_

namespace std {}
using namespace std;

#include <vector>
#include <string>
#include <iostream>
#include "H_Keys.h"
#include "H_Standard.h"

#define BH_DEFAULT_X 100
#define BH_DEFAULT_Y 100

//interface to joystick
class HJoystick
{
public:
	virtual ~HJoystick();
	virtual bool IsValid() = 0;
	virtual const char *GetDescription() = 0;
	virtual int GetNumAxis() = 0;
	virtual int GetNumButtons() = 0;
	virtual void UpdateState() = 0;
	virtual REAL GetAxisPos(int i) = 0;
	virtual bool GetButtonPos(int i) = 0;
	virtual bool SetAcquire(bool Active) = 0;
	virtual bool SetForceFeedback(REAL x,REAL y) =0;
};

//this class is used internally to keep data about the (OS specific) window
//and display, meaning that 2 HWindows of the same app might use a different keyboard etc...
//it has to be virtual because we can't put the (OS specific) members of
//this object in this header
class HWindow
{
public:
	virtual ~HWindow();
	//to do with keyboard state: (asynchron)
	virtual const char* GetKeyboardDescription() = 0;
	virtual bool IsPressed(SDL_Scancode k) = 0;
	virtual HJoystick* GetJoystick() = 0;
	//make this Window the current opengl rendering window
	virtual void MakeCurrent() = 0;
	virtual void SwapBuffers() = 0;
	virtual int getWidth() = 0;
	virtual int getHeight() = 0;
	//number of pixels per unit of window size
	virtual float getPixelDensity() = 0;
	//text input events are only needed while the console is open
	virtual void SetTextInput(bool active) = 0;
};

class HAppData;

//derive from this class to create a new (non graphic) application
class HApplication
{
public:
	HApplication();
	virtual ~HApplication();

	static int TimeRefreshRate();
//for window title etc...
	virtual const char *name() = 0;
//elapsed time since last called
	virtual void on_idle(unsigned int elapsed_time) = 0;
};

//derive from this class to create a new graphic application
//it will render to a (single) opengl window (for now...)
class HglApplication : public HApplication
{
public:
	HglApplication(int width, int height, bool full_screen);
	virtual ~HglApplication();

//screen mode manipulation:
	unsigned int GetScreenMode();
	bool SetScreenMode(unsigned int ScreenMode, ostream &out); //SetScreenMode returns true if successful
	void PrintScreenMode(unsigned int ScreenMode, ostream &out); //write screen mode information
	void PrintAllScreenModes(ostream &out);
//events
	virtual void draw_init() = 0; //init is called after the window is opened
	virtual void draw() = 0;
	virtual void key_down(SDL_Scancode AHKey, SDL_Keycode c) = 0;
	virtual void text_input(const char* text) = 0;
	virtual void resize(unsigned int width, unsigned int height) = 0;
	virtual void set_active(bool active) = 0;
public:
//OS specific window
	HWindow *m_window;
};

const char *ConfigurationFileName();
void HErrorExit(const char *E);

void Add(HglApplication *app);

#endif //_H_MAIN_H_
