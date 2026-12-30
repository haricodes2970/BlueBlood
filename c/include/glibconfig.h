/* Portable multi-distro Linux shim for GLib's architecture-specific glibconfig.h */
#if defined(__has_include)
#  if __has_include("/usr/lib64/glib-2.0/include/glibconfig.h")
#    include "/usr/lib64/glib-2.0/include/glibconfig.h"
#  elif __has_include("/usr/lib/x86_64-linux-gnu/glib-2.0/include/glibconfig.h")
#    include "/usr/lib/x86_64-linux-gnu/glib-2.0/include/glibconfig.h"
#  elif __has_include("/usr/lib/aarch64-linux-gnu/glib-2.0/include/glibconfig.h")
#    include "/usr/lib/aarch64-linux-gnu/glib-2.0/include/glibconfig.h"
#  elif __has_include("/usr/lib/glib-2.0/include/glibconfig.h")
#    include "/usr/lib/glib-2.0/include/glibconfig.h"
#  else
#    error "glibconfig.h not found; install glib2-devel / libglib2.0-dev"
#  endif
#else
#  include "/usr/lib64/glib-2.0/include/glibconfig.h"
#endif
