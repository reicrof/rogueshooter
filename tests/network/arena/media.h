#pragma once
#ifdef RELAY_SDL2
#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#else
#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#endif

namespace relay
{
#ifdef RELAY_SDL2
inline bool initVideo()
{
   return SDL_Init(SDL_INIT_VIDEO) == 0;
}
inline SDL_Window *window(const char *title, bool hidden)
{
   return SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1152, 648,
                           SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | (hidden ? SDL_WINDOW_HIDDEN : 0));
}
inline void captureMouse(SDL_Window *, bool active)
{
   SDL_SetRelativeMouseMode(active ? SDL_TRUE : SDL_FALSE);
}
inline bool closed(SDL_Event &e)
{
   return e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE);
}
inline bool unfocused(SDL_Event &e)
{
   return e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST;
}
inline SDL_Keycode key(SDL_Event &e)
{
   return e.type == SDL_KEYDOWN && !e.key.repeat ? e.key.keysym.sym : 0;
}
constexpr auto mouseDown = SDL_MOUSEBUTTONDOWN, mouseUp = SDL_MOUSEBUTTONUP, mouseMotion = SDL_MOUSEMOTION;
constexpr auto quitKey = SDLK_q, muteKey = SDLK_m;
using Sound = SDL_AudioDeviceID;
inline Sound audioOpen()
{
   if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
      return 0;
   SDL_AudioSpec spec{};
   spec.format = AUDIO_F32;
   spec.channels = 1;
   spec.freq = 48000;
   spec.samples = 512;
   auto device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
   if (device)
      SDL_PauseAudioDevice(device, 0);
   return device;
}
inline void audioClose(Sound device)
{
   SDL_CloseAudioDevice(device);
}
inline void audioPlay(Sound device, const float *data, int size)
{
   if (SDL_GetQueuedAudioSize(device) < 24000)
      SDL_QueueAudio(device, data, size);
}
inline void closeGL(SDL_GLContext gl)
{
   SDL_GL_DeleteContext(gl);
}
#else
inline bool initVideo()
{
   return SDL_Init(SDL_INIT_VIDEO);
}
inline SDL_Window *window(const char *title, bool hidden)
{
   return SDL_CreateWindow(title, 1152, 648, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                             (hidden ? SDL_WINDOW_HIDDEN : 0));
}
inline void captureMouse(SDL_Window *win, bool active)
{
   SDL_SetWindowRelativeMouseMode(win, active);
}
inline bool closed(SDL_Event &e)
{
   return e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED;
}
inline bool unfocused(SDL_Event &e)
{
   return e.type == SDL_EVENT_WINDOW_FOCUS_LOST;
}
inline SDL_Keycode key(SDL_Event &e)
{
   return e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat ? e.key.key : 0;
}
constexpr auto mouseDown = SDL_EVENT_MOUSE_BUTTON_DOWN, mouseUp = SDL_EVENT_MOUSE_BUTTON_UP,
               mouseMotion = SDL_EVENT_MOUSE_MOTION;
constexpr auto quitKey = SDLK_Q, muteKey = SDLK_M;
using Sound = SDL_AudioStream *;
inline Sound audioOpen()
{
   if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
      return nullptr;
   SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
   auto device = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
   if (device)
      SDL_ResumeAudioStreamDevice(device);
   return device;
}
inline void audioClose(Sound device)
{
   SDL_DestroyAudioStream(device);
}
inline void audioPlay(Sound device, const float *data, int size)
{
   if (SDL_GetAudioStreamQueued(device) < 24000)
      SDL_PutAudioStreamData(device, data, size);
}
inline void closeGL(SDL_GLContext gl)
{
   SDL_GL_DestroyContext(gl);
}
#endif
} // namespace relay
