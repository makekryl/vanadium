import generator.model as model

from .builder import SourceCodeBuilder, TypeEntry, TypesRegistry
from .cpp_utils import as_enum_v, lines_to_comment, lines_to_multiline_comment


def _underlying_type_for(enum: model.Enum) -> str:
  if enum.name == "SemanticTokenModifiers":  # TODO
    return "std::uint16_t"

  is_int = all(isinstance(item.value, int) for item in enum.values)

  underlying_type = "std::uint8_t"
  if is_int and any(
    isinstance(item.value, int) and item.value < 0 for item in enum.values
  ):
    underlying_type = (
      "std::int32_t"  # TODO: more generic solution, this targets ErrorCodes enum only
    )
  return underlying_type


def _is_flag_enum(enum: model.Enum) -> bool:
  return enum.name in ("SemanticTokenModifiers",)


def generate_enum(enum: model.Enum) -> TypeEntry:
  is_int = all(isinstance(item.value, int) for item in enum.values)

  buf = SourceCodeBuilder()

  if enum.documentation:
    buf.write_all(
      lines_to_multiline_comment(enum.documentation.splitlines(keepends=False))
    )

  buf.write(f"enum class {enum.name} : {_underlying_type_for(enum)} {{")
  with buf.indented():
    if _is_flag_enum(enum):
      buf.write("kUnset = 0,")
      for i, item in enumerate(enum.values):
        if item.documentation:
          buf.newline()
          buf.write_all(lines_to_comment(item.documentation.splitlines(keepends=False)))
        val = f" = {item.value}" if is_int else ""
        buf.write(f"{as_enum_v(item.name)}{val} = 1 << {i},")
    else:
      for i, item in enumerate(enum.values):
        if item.documentation:
          if i != 0:
            buf.newline()
          buf.write_all(lines_to_comment(item.documentation.splitlines(keepends=False)))
        val = f" = {item.value}" if is_int else ""
        buf.write(f"{as_enum_v(item.name)}{val},")

  buf.write("};")
  buf.newline()

  codecbuf = None
  if not is_int and all(isinstance(item.value, str) for item in enum.values):
    codecbuf = SourceCodeBuilder()
    codecbuf.write("template<>")
    codecbuf.write(f"struct glz::meta<lsp::{enum.name}> {{")
    with codecbuf.indented():
      codecbuf.write(f"using enum lsp::{enum.name};")
      codecbuf.write("static constexpr auto value = enumerate(")
      with codecbuf.indented():
        total = len(list(enum.values))
        for i, item in enumerate(enum.values):
          comma = "," if i != (total - 1) else ""
          codecbuf.write(f'"{item.value}", {as_enum_v(item.name)}{comma}')
      codecbuf.write(");")
    codecbuf.write("};")

  return TypeEntry(buf, codec=codecbuf)


def generate_enums(spec: model.LSPModel) -> TypesRegistry:
  reg = TypesRegistry()
  for enum in spec.enumerations:
    if enum.name in ("LanguageKind",):
      buf = SourceCodeBuilder()
      buf.write(f"using {enum.name} = std::string_view;")
      reg[enum.name] = TypeEntry(buf)
      continue
    reg[enum.name] = generate_enum(enum)
  return reg
