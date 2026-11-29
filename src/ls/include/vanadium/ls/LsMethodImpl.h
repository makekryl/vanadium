#pragma once

#include <LSProtocolCodec.h>
#include <LSProtocolCodecEx.h>

#include <vanadium/lib/jsonrpc/Server.h>

#define VLS_METHOD_REGISTRATOR(METHOD)                                               \
  void ::vanadium::ls::methods::METHOD::Register(::vanadium::ls::LsServer& server) { \
    RegisterImpl<::vanadium::ls::methods::METHOD>(server);                           \
  }
