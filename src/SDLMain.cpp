
#include "H_Standard.h"

#include "H_Keys.h"
#include "H_Main.h"

#include "CarWorldClient.h"
#if CARWORLD_ENABLE_NETWORKING
#include "CarWorldNet.h"
#include "CarWorldServer.h"
#endif
#include "SDLJoystick.h"

#include <algorithm>
#include <ctype.h>
#include <cstdlib>
#include <iostream>
#include <map>

#include <stdio.h>

#include <sys/timeb.h>
#include <time.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#if CARWORLD_ENABLE_NETWORKING
#include <SDL3_net/SDL_net.h>
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

HWindow::~HWindow() {}
HJoystick::~HJoystick(){}

class HSDLWindow : public HWindow
{
public:
	HSDLWindow(const char* name, int width, int height, bool full_screen);
	virtual ~HSDLWindow();
	bool IsPressed(SDL_Scancode k);
	const char* GetKeyboardDescription();
	HJoystick* GetJoystick();
	virtual void MakeCurrent();
	virtual void SwapBuffers();
	virtual int getWidth();
	virtual int getHeight();
	virtual float getPixelDensity();
	virtual void SetTextInput(bool active);
private:
	SDL_Window* displayWindow;
	SDL_GLContext glContext;
};


void HErrorExit(const char *E)
{
	cout << E << endl << flush;
	exit(1);
}

//CLASS HSDLWindow
HSDLWindow::HSDLWindow(const char* name, int width, int height, bool full_screen)
{
	SDL_WindowFlags flags = SDL_WINDOW_OPENGL;
	if (full_screen)
		flags |= SDL_WINDOW_FULLSCREEN; //| SDL_WINDOW_BORDERLESS
	else
		flags |= SDL_WINDOW_RESIZABLE;
#ifdef __EMSCRIPTEN__
	flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
	//WebGL 2
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	//without this the page would shine through the shadows
	SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
	//for the shadows
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
	SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
	SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
#endif
	displayWindow = SDL_CreateWindow(
		name,
		width,
		height,
		flags
	);
	if (displayWindow==NULL)
		throw HException(string("SDL could not create a window: ")+SDL_GetError());

	glContext = SDL_GL_CreateContext(displayWindow);
	if (glContext==NULL)
	{
		SDL_DestroyWindow(displayWindow);
		displayWindow = NULL;
		throw HException(string("SDL could not create an OpenGL context: ")+SDL_GetError());
	}
#ifndef __EMSCRIPTEN__ //see SetTextInput()
	if (!SDL_StartTextInput(displayWindow))
	{
		SDL_GL_DestroyContext(glContext);
		SDL_DestroyWindow(displayWindow);
		glContext = NULL;
		displayWindow = NULL;
		throw HException(string("SDL could not enable text input: ")+SDL_GetError());
	}
#endif
}

HSDLWindow::~HSDLWindow()
{
	if (displayWindow!=NULL)
		SDL_StopTextInput(displayWindow);
	if (glContext!=NULL)
		SDL_GL_DestroyContext(glContext);
	if (displayWindow!=NULL)
		SDL_DestroyWindow(displayWindow);
}

const char *HSDLWindow::GetKeyboardDescription()
{
	return "SDL keyboard";
}

bool HSDLWindow::IsPressed(SDL_Scancode k)
{
	const bool* keys = SDL_GetKeyboardState(NULL);
	if (keys==NULL)
		return false;
	return keys[k];
}

HJoystick* HSDLWindow::GetJoystick()
{
	SDLJoystick* joystick = new SDLJoystick(0);
	if (!joystick->IsValid())
	{
		delete joystick;
		return NULL;
	}
	return joystick;
}

void HSDLWindow::MakeCurrent()
{
	if (!SDL_GL_MakeCurrent(displayWindow, glContext))
		throw HException(string("SDL could not activate the OpenGL context: ")+SDL_GetError());
}

void HSDLWindow::SwapBuffers()
{
	SDL_GL_SwapWindow(displayWindow);
}

int HSDLWindow::getWidth()
{
	int w=0,h=0;
	SDL_GetWindowSizeInPixels(displayWindow, &w, &h);
	return w;
}

int HSDLWindow::getHeight()
{
	int w=0,h=0;
	SDL_GetWindowSizeInPixels(displayWindow, &w, &h);
	return h;
}

float HSDLWindow::getPixelDensity()
{
	return SDL_GetWindowPixelDensity(displayWindow);
}

void HSDLWindow::SetTextInput(bool active)
{
#ifdef __EMSCRIPTEN__
	//while text input is on, the browser also reacts to the keys itself
	//(space scrolls the page...) so only use it when it is needed
	if (active)
		SDL_StartTextInput(displayWindow);
	else
		SDL_StopTextInput(displayWindow);
#else
	(void)active; //always on
#endif
}

//default implementations for the application functions:
//CLASS HApplication
HApplication::HApplication() {}
HApplication::~HApplication() {}
const char* HApplication::name() {return "generic HApplication";}
void HApplication::on_idle(unsigned int elapsed_time) {}

int HApplication::TimeRefreshRate()
{
	return 1000;
}

//CLASS HglApplication
HglApplication::HglApplication(int width, int height, bool full_screen) : m_window(new HSDLWindow("CarWorld", width,height,full_screen)) {}
HglApplication::~HglApplication() {delete m_window;}
void HglApplication::draw_init() {}
void HglApplication::key_down(SDL_Scancode AHKey, SDL_Keycode c) {}
void HglApplication::resize(unsigned int width, unsigned int height) {}
void HglApplication::set_active(bool active) {(void)active;}
void HglApplication::draw() {}


//START Screen managment functions
unsigned int HglApplication::GetScreenMode()
{
//BUG implement this function
	cout << "WARNING: this function is not yet implemented." << endl;
	return 0;
}

bool HglApplication::SetScreenMode(unsigned int ScreenMode, ostream &out)
{
//BUG implement this function
	cout << "WARNING: this function is not yet implemented." << endl;
	return false;
}

void HglApplication::PrintScreenMode(unsigned int ScreenMode, ostream &out)
{
//BUG implement this function
	cout << "WARNING: this function is not yet implemented." << endl;
}

void HglApplication::PrintAllScreenModes(ostream &out)
{
//BUG implement this function
	cout << "WARNING: this function is not yet implemented." << endl;
}

const char* ConfigurationFileName()
{
	return "carworld.cfg";
}

int find(int argc, char **argv, const char *v)
{
	int i=0;
	while (i<argc && strcmp(argv[i],v)) i++;
	return i;
}

extern ofstream herr;

struct MainLoop
{
	HApplication *app;
	HglApplication *graphical_app; //NULL in server mode
	Uint64 CurrentTime;
};

//handle the pending events, then simulate and draw one frame
//returns false when it is time to quit
static bool RunFrame(MainLoop &loop)
{
	bool done = false;
	if (loop.graphical_app!=NULL)
	{
		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			switch(event.type)
			{
			case SDL_EVENT_KEY_DOWN:
				if (event.key.key==SDLK_ESCAPE)
					done = true;
				else
					loop.graphical_app->key_down(
						event.key.scancode,
						event.key.key
					);
				break;
			case SDL_EVENT_TEXT_INPUT:
				loop.graphical_app->text_input(event.text.text);
				break;
			case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
				loop.graphical_app->resize(
					event.window.data1,
					event.window.data2
				);
				break;
			case SDL_EVENT_WINDOW_FOCUS_GAINED:
				loop.graphical_app->set_active(true);
				break;
			case SDL_EVENT_WINDOW_FOCUS_LOST:
				loop.graphical_app->set_active(false);
				break;
			case SDL_EVENT_QUIT:
				done = true;
				break;
			}
		}
	}
	Uint64 NewTime = SDL_GetTicks();
	unsigned int ElapsedTime = static_cast<unsigned int>(NewTime-loop.CurrentTime);
	loop.CurrentTime = NewTime;
#ifdef __EMSCRIPTEN__
	//Browsers stop calling us while the page is hidden.
	//Do not mistake that for a very low frame rate.
	ElapsedTime = std::min(ElapsedTime, 100u);
#endif
	loop.app->on_idle(ElapsedTime);
#ifndef __EMSCRIPTEN__ //on_idle has already drawn this frame
	if (loop.graphical_app!=NULL)
		loop.graphical_app->draw();
	else
		SDL_Delay(1);
#endif
	return !done;
}

#ifdef __EMSCRIPTEN__
static CarWorldClient *web_client = NULL;

static void ShowWebError(const char *message)
{
	EM_ASM({if (Module['showError']) Module['showError'](UTF8ToString($0));}, message);
}

static void RunWebFrame(void *loop)
{
	try
	{
		//there is nothing to quit to, so ignore the return value
		RunFrame(*static_cast<MainLoop*>(loop));
	}
	catch (const HException &E)
	{
		emscripten_cancel_main_loop();
		ShowWebError(E.what());
	}
}

//functions called by the web page
extern "C"
{

EMSCRIPTEN_KEEPALIVE void carworld_command(const char *command)
{
	if (web_client!=NULL)
		web_client->pars_command(command);
}

EMSCRIPTEN_KEEPALIVE void carworld_touch(float steer, float gas_brake, int hand_brake)
{
	if (web_client!=NULL)
		web_client->set_touch(steer, gas_brake, hand_brake!=0);
}

EMSCRIPTEN_KEEPALIVE void carworld_touch_layout(int active)
{
	if (web_client!=NULL)
		web_client->set_touch_layout(active!=0);
}

}
#endif //__EMSCRIPTEN__

int main(int argc, char *argv[])
{
	cout << "Hello" << endl;
	streambuf* cout_streambuf = cout.rdbuf();
	HApplication* app = NULL;
	HglApplication* graphical_app = NULL;
	bool sdl_initialized = false;
#if CARWORLD_ENABLE_NETWORKING
	bool network_initialized = false;
#endif
	try
	{
#if CARWORLD_ENABLE_NETWORKING
		int server_argument = find(argc,argv,"-server");
		bool server_mode = server_argument!=argc;
		Uint16 server_port = DEFAULT_PORT;
		if (server_mode && server_argument+1<argc)
		{
			char *end = NULL;
			long port = strtol(argv[server_argument+1], &end, 10);
			if (end==argv[server_argument+1] || *end!='\0' ||
				port<1 || port>65535)
				throw HException("server port must be an integer from 1 to 65535.");
			server_port = static_cast<Uint16>(port);
		}
#else
		bool server_mode = false;
#endif

		SDL_InitFlags subsystems = server_mode
			? 0
			: SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC;
		if (!SDL_Init(subsystems))
			throw HException(string("SDL could not initialize: ")+SDL_GetError());
		sdl_initialized = true;

#if CARWORLD_ENABLE_NETWORKING
		if (!NET_Init())
			throw HException(string("SDL_net could not initialize: ")+SDL_GetError());
		network_initialized = true;
#endif

		{
			int CompileVer = SDL_VERSION;
			cout << "SDL compile time version: "
				<< SDL_VERSIONNUM_MAJOR(CompileVer) << "."
				<< SDL_VERSIONNUM_MINOR(CompileVer) << "."
				<< SDL_VERSIONNUM_MICRO(CompileVer) << endl;
		}

		{
			int DynamicVer = SDL_GetVersion();
			cout << "SDL run time version: "
				<< SDL_VERSIONNUM_MAJOR(DynamicVer) << "."
				<< SDL_VERSIONNUM_MINOR(DynamicVer) << "."
				<< SDL_VERSIONNUM_MICRO(DynamicVer) << endl;
		}

		{
			cout << ((SDL_BYTEORDER==SDL_LIL_ENDIAN) ? "little endian" : "big endian") << endl;
		}

#if CARWORLD_ENABLE_NETWORKING
		if (server_mode)
			app = new CarWorldServer(server_port);
		else
#endif
		{
			bool full_screen = find(argc,argv,"-f")!=argc;
			CarWorldClient *client = new CarWorldClient(full_screen);
			graphical_app = client;
			app = graphical_app;
#ifdef __EMSCRIPTEN__
			web_client = client;
#endif
		}

		MainLoop loop = {app, graphical_app, SDL_GetTicks()};
#ifdef __EMSCRIPTEN__
		//A web page can not loop: the browser calls us back for every frame.
		//The application lives on after main() returns.
		emscripten_set_main_loop_arg(RunWebFrame, new MainLoop(loop), 0, false);
		return 0;
#endif
		while (RunFrame(loop));
		delete app;
		app = NULL;
		graphical_app = NULL;
		cout.rdbuf(cout_streambuf);
#if CARWORLD_ENABLE_NETWORKING
		NET_Quit();
		network_initialized = false;
#endif
		SDL_Quit();
		sdl_initialized = false;
		return 0;
	}
	catch (const HException &E)
	{
	//resor cout to normal
		cout.rdbuf(cout_streambuf);

	//write the error message in log file and standard out
		herr << E.what() << endl << flush;
		cout << E.what() << endl << flush;
#ifdef __EMSCRIPTEN__
		ShowWebError(E.what());
#endif

	//free resources
	//we do this last in case it crashes...
		delete app;
#if CARWORLD_ENABLE_NETWORKING
		if (network_initialized)
			NET_Quit();
#endif
		if (sdl_initialized)
			SDL_Quit();

		return 1;
	}
}
