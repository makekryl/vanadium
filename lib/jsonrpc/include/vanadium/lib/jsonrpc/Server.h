#pragma once

#include <string_view>
#include <unordered_map>
#include <variant>

#include <glaze/json.hpp>

#include <vanadium/lib/FunctionRef.h>

#include "vanadium/lib/jsonrpc/Common.h"

// Based on <glaze/ext/jsonrpc.hpp>

namespace vanadium::lib::jsonrpc {

namespace detail {
class OpaqueServer {
 protected:
  OpaqueServer() = default;

  using CallResult = std::variant<std::monostate, GenericResponse, std::string_view>;
  using OpaqueHandlerFn = CallResult (*)();
  void GenericBind(std::string_view method, OpaqueHandlerFn handler);

 public:
  void Unbind(std::string_view method);
  [[nodiscard]] bool IsBound(std::string_view method) const noexcept;

 protected:
  std::optional<std::string_view> GenericCall(std::string& res_buffer, std::string_view json_request,
                                              lib::FunctionRef<CallResult(OpaqueHandlerFn, id_t req_id)>) const;
  static GenericResponse ResponseSerializationError(id_t req_id, const glz::error_ctx&);

 private:
  std::unordered_map<std::string_view, OpaqueHandlerFn> handlers_;
};
}  // namespace detail

template <typename TContext>
class Server : public detail::OpaqueServer {
  template <auto Fn>
  struct RequestHandlerTraits;

  template <typename TParams, typename TResult, ExpectedResult<TResult> (*Fn)(TContext&, const TParams&)>
  struct RequestHandlerTraits<Fn> {
    using Params = TParams;
    using Result = TResult;
  };
  template <typename TParams, void (*Fn)(TContext&, const TParams&)>
  struct RequestHandlerTraits<Fn> {
    using Params = TParams;
    using Result = void;
  };

 public:
  Server() = default;

  template <auto HandlerFn>
    requires requires {
      typename RequestHandlerTraits<HandlerFn>::Params;
      typename RequestHandlerTraits<HandlerFn>::Result;
    }
  void Bind(std::string_view method) {
    GenericBind(method, reinterpret_cast<OpaqueHandlerFn>(&Invoke<HandlerFn>));
  }

  std::optional<std::string_view> Call(TContext& ctx, std::string& res_buffer, std::string_view json_request) const {
    return GenericCall(res_buffer, json_request, [&](OpaqueHandlerFn handler, id_t req_id) -> CallResult {
      return reinterpret_cast<TypedHandlerFn>(handler)(ctx, req_id, json_request, res_buffer);
    });
  }

 private:
  template <auto HandlerFn>
  static std::variant<std::monostate, GenericResponse, std::string_view> Invoke(TContext& ctx, id_t req_id,
                                                                                std::string_view req_json,
                                                                                std::string& res_buffer) {
    using Params = RequestHandlerTraits<HandlerFn>::Params;
    using Result = RequestHandlerTraits<HandlerFn>::Result;

    const glz::expected<Request<Params>, glz::error_ctx>& params_req{glz::read_json<Request<Params>>(req_json)};
    if (!params_req.has_value()) {
      return GenericResponse{.id = std::move(req_id), .error = Error::invalid(params_req.error(), req_json)};
    }

    const auto invoke_handler = [&] -> auto {
      return HandlerFn(ctx, params_req->params);
    };

    if constexpr (std::is_same_v<Result, void>) {
      // Notification
      invoke_handler();
      return std::monostate{};
    } else {
      const std::expected<Result, Error>& result = invoke_handler();
      if (!result.has_value()) {
        return GenericResponse{.id = std::move(req_id), .error = std::move(result.error())};
      }

      const Response<Result> response{.id = std::move(req_id), .result = std::move(*result)};
      if (const glz::error_ctx& err = glz::write_json(response, res_buffer); err) [[unlikely]] {
        return ResponseSerializationError(req_id, err);
      }

      return res_buffer;
    }
  }

  using TypedHandlerFn = CallResult (*)(  //
      TContext&,                          // ctx
      id_t,                               // req_id
      std::string_view,                   // req_json
      std::string&                        // res_buffer
  );
};
};  // namespace vanadium::lib::jsonrpc
