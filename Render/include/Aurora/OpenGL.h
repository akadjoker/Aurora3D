/** ****************************************************************************
  Aurora Engine - Cross-platform OpenGL header.
    - Desktop (Windows/Linux/macOS):  glad (function-pointer loader)
    - Web (Emscripten):               <GL/gl.h>
    - Android (GLES):                 <GLES3/gl3.h>
    - iOS/macOS:                      <OpenGL/gl3.h>
**************************************************************************** */
#ifndef __Aurora_OpenGL_H__
#define __Aurora_OpenGL_H__

#if defined(__EMSCRIPTEN__)
    #define AURORA_GL_WEB 1
    #include <GL/gl.h>

#elif defined(__ANDROID__)
    #define AURORA_GL_ANDROID 1
    #include <GLES3/gl3.h>
    #include <GLES3/gl3ext.h>

#elif defined(__APPLE__)
    #define AURORA_GL_APPLE 1
    #include <OpenGL/gl3.h>

#else
    #define AURORA_GL_DESKTOP 1
    #include <glad.h>

#endif
 
#endif // __Aurora_OpenGL_H__
