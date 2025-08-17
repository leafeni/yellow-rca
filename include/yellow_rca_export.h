#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
  #ifdef YRCA_BUILD
    #define YRCA_API __declspec(dllexport)
  #else
    #define YRCA_API __declspec(dllimport)
  #endif
  #define YRCA_LOCAL
#else
  #if __GNUC__ >= 4
    #define YRCA_API   __attribute__((visibility("default")))
    #define YRCA_LOCAL __attribute__((visibility("hidden")))
  #else
    #define YRCA_API
    #define YRCA_LOCAL
  #endif
#endif
