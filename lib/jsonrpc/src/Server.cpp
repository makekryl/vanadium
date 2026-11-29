#include "vanadium/lib/jsonrpc/Server.h"

#include <glaze/json.hpp>

#include "vanadium/lib/jsonrpc/Common.h"

namespace vanadium::lib::jsonrpc::detail {
void OpaqueServer::GenericBind(std::string_view method, OpaqueHandlerFn handler) {
  assert(!handlers_.contains(method) && "Method is already bound");
  handlers_[method] = handler;
}
void OpaqueServer::Unbind(std::string_view method) {
  assert(handlers_.contains(method) && "Method is not bound");
  handlers_.erase(method);
}

[[nodiscard]] bool OpaqueServer::IsBound(std::string_view method) const noexcept {
  return handlers_.contains(method);
}

std::optional<std::string_view> OpaqueServer::GenericCall(
    std::string& res_buffer, std::string_view json_request,
    lib::FunctionRef<CallResult(OpaqueHandlerFn, id_t req_id)> call_handler) const {
  const auto write_generic_response = [&](const GenericResponse& generic_res) -> std::string_view {
    if (const glz::error_ctx err = glz::write_json(generic_res, res_buffer); err) {
      res_buffer.assign(glz::format_error(err));
    }
    return res_buffer;
  };

  if (auto parse_err{glz::validate_json(json_request)}) {
    return write_generic_response({
        .id = -1,
        .error = Error{.code = ErrorCode::kParseError, .data = glz::format_error(parse_err, json_request)},
    });
  }

  const glz::expected<GenericRequest, glz::error_ctx> request{glz::read_json<GenericRequest>(json_request)};

  if (!request.has_value()) {
    auto id{glz::get_as_json<id_t, "/id">(json_request)};
    return write_generic_response({
        .id = id.has_value() ? std::move(*id) : -1,
        .error = Error::invalid(request.error(), json_request),
    });
  }

  if (request->version != kJsonRpcVersion) {
    return write_generic_response({
        .id = std::move(request->id),
        .error = Error::version(request->version),
    });
  }

  auto it = handlers_.find(request->method);
  if (it == handlers_.end()) {
    return write_generic_response({
        .id = std::move(request->id),
        .error = Error::method(request->method),
    });
  }

  const auto result = call_handler(it->second, request->id);
  if (std::holds_alternative<std::string_view>(result)) {
    return std::get<std::string_view>(result);
  }
  if (std::holds_alternative<GenericResponse>(result)) {
    return write_generic_response(std::get<GenericResponse>(result));
  }
  if (std::holds_alternative<std::monostate>(result)) {
    return std::nullopt;
  }
  std::unreachable();
}

GenericResponse OpaqueServer::ResponseSerializationError(id_t req_id, const glz::error_ctx& err) {
  return {
      .id = std::move(req_id),
      .error =
          Error{
              .code = ErrorCode::kInternal,
              .data = glz::format_error(err),
              .message = "Failed to serialize response",
          },
  };
}

}  // namespace vanadium::lib::jsonrpc::detail
