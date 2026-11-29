#pragma once

#include <vanadium/lib/jsonrpc/Common.h>

namespace vanadium::lib::jsonrpc {
template <typename TContext>
class Server;
}

namespace vanadium::ls {

class LsContext;

using LsServer = lib::jsonrpc::Server<LsContext>;

namespace rpc {

template <typename T>
using ExpectedResult = lib::jsonrpc::ExpectedResult<T>;

template <glz::string_literal Name, typename Params, typename Result>
struct Method {
  static constexpr auto kMethodName = Name;
  using TParams = Params;
  using TResult = Result;

 protected:
  template <typename Self, typename TServer>
  static void RegisterImpl(TServer& server) {
    server.template Bind<&Self::invoke>(Self::kMethodName);
  }
};

}  // namespace rpc

}  // namespace vanadium::ls
