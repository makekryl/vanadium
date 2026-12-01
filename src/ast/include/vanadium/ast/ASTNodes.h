#pragma once

#include <cassert>
#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

#include "vanadium/ast/ASTTypes.h"

namespace vanadium::ast {

// NOLINTBEGIN(readability-identifier-naming)
enum class TokenKind : std::uint8_t {
  kSentinel,

  ILLEGAL,

  kEOF,
  UNTERMINATED,
  MALFORMED,

  // literal_beg,
  COMMENT,
  PREPROC,

  // Identifiers and basic type literals
  // (these tokens stand for classes of literals)
  IDENT,        // main
  INT,          // 12345
  FLOAT,        // 123.45
  STRING,       // "abc"
  BITSTRING,    // '101?F'B
  HEXSTRING,    // '101?F'H
  OCTETSTRING,  // '101?F'O
  MODIF,        // @fuzzy
  // literal_end,

  // operator_beg,
  // Operators and delimiters
  INC,  // ++
  ADD,  // +
  SUB,  // -
  DEC,  // --
  MUL,  // *
  DIV,  // /

  SHL,     // <<
  ROL,     // <@
  SHR,     // >>
  ROR,     // @>
  CONCAT,  // &

  REDIR,       // ->
  DECODE,      // =>
  ANY,         // ?
  EXCL,        // !
  RANGE,       // ..
  ELLIPSIS,    // ...
  ASSIGN,      // :=
  COLONCOLON,  // ::

  EQ,  // ==
  NE,  // !=
  LT,  // <
  LE,  // <=
  GT,  // >
  GE,  // >=

  LPAREN,  // (
  LBRACK,  // [
  LBRACE,  // {
  COMMA,   // ,
  DOT,     // .

  RPAREN,     // )
  RBRACK,     // ]
  RBRACE,     // }
  SEMICOLON,  // ;
  COLON,      // :
  // operator_end,

  // keyword_beg,
  // Keywords
  MOD,  // mod
  REM,  // rem

  AND,  // and
  OR,   // or
  XOR,  // xor
  NOT,  // not

  AND4B,  // and4b
  OR4B,   // or4b
  XOR4B,  // xor4b
  NOT4B,  // not4b

  ADDRESS,
  ALIVE,
  ALL,
  ALT,
  ALTSTEP,
  ANYKW,
  BREAK,
  CASE,
  CHARSTRING,
  CLASS,
  COMPONENT,
  CONST,
  CONTINUE,
  CONTROL,
  CREATE,
  DECMATCH,
  DISPLAY,
  DO,
  ELSE,
  ENCODE,
  ENUMERATED,
  ERROR,
  EXCEPT,
  EXCEPTION,
  EXTENDS,
  EXTENSION,
  EXTERNAL,
  FAIL,
  FALSE,
  FOR,
  FRIEND,
  FROM,
  FUNCTION,
  GOTO,
  GROUP,
  IF,
  IFPRESENT,
  IMPLIES,
  IMPORT,
  IN,
  INCONC,
  INOUT,
  INTERLEAVE,
  LABEL,
  LANGUAGE,
  LENGTH,
  MAP,
  MESSAGE,
  MIXED,
  MODIFIES,
  MODULE,
  MODULEPAR,
  MTC,
  kNaN,
  kINFINITY,
  NOBLOCK,
  NONE,
  kNULL,
  OF,
  OMIT,
  ON,
  OPTIONAL,
  OUT,
  OVERRIDE,
  PARAM,
  PASS,
  PATTERN,
  PORT,
  PRESENT,
  PRIVATE,
  PROCEDURE,
  PUBLIC,
  REALTIME,
  RECORD,
  REGEXP,
  REPEAT,
  RETURN,
  RUNS,
  SELECT,
  SENDER,
  SET,
  SIGNATURE,
  STEPSIZE,
  SYSTEM,
  TEMPLATE,
  TESTCASE,
  TIMER,
  TIMESTAMP,
  TO,
  TRUE,
  TYPE,
  UNION,
  UNIVERSAL,
  UNMAP,
  VALUE,
  VAR,
  VARIANT,
  WHILE,
  WITH,
  keyword_end,

  kTokenKindEnd
};
// NOLINTEND(readability-identifier-naming)

// NOLINTBEGIN(readability-identifier-naming)
enum class NodeKind : std::uint8_t {
  RootNode,
  ErrorNode,

  ValueLiteral,
  CompositeLiteral,

  expr_begin_,
  Ident,
  CompositeIdent,
  ParametrizedIdent,
  UnaryExpr,
  PostExpr,
  AssignmentExpr,
  BinaryExpr,
  ParenExpr,
  ArrayExpr,
  SelectorExpr,
  IndexExpr,
  CallExpr,
  LengthExpr,
  RedirectExpr,
  ValueExpr,
  ParamExpr,
  FromExpr,
  ModifiesExpr,
  RegexpExpr,
  PatternExpr,
  DecmatchExpr,
  DynamicExpr,
  DecodedExpr,
  DefKindExpr,
  ExceptExpr,
  expr_end_,

  stmt_begin_,
  BlockStmt,
  DeclStmt,
  ExprStmt,
  BranchStmt,
  ReturnStmt,
  AltStmt,
  CallStmt,
  ForStmt,
  ForRangeStmt,
  WhileStmt,
  DoWhileStmt,
  IfStmt,
  SelectStmt,
  CaseClause,
  CommClause,
  stmt_end_,

  typespec_begin_,
  RefSpec,
  StructSpec,
  ListSpec,
  MapSpec,
  EnumSpec,
  BehaviourSpec,
  typespec_end,

  decl_begin_,
  Field,
  ValueDecl,
  Declarator,
  TemplateDecl,
  ModuleParameterGroup,
  FuncDecl,
  ConstructorDecl,
  SignatureDecl,
  SubTypeDecl,
  StructTypeDecl,
  ClassTypeDecl,
  MapTypeDecl,
  EnumTypeDecl,
  BehaviourTypeDecl,
  PortTypeDecl,
  PortAttribute,
  PortMapAttribute,
  ComponentTypeDecl,
  FormalPar,
  TypePar,
  decl_end_,

  module_begin_,
  Module,
  Definition,
  ControlPart,
  ImportDecl,
  GroupDecl,
  FriendDecl,
  module_end,

  misc_begin_,
  LanguageSpec,
  RestrictionSpec,
  RunsOnSpec,
  SystemSpec,
  MtcSpec,
  ReturnSpec,
  FormalPars,
  TypePars,
  WithSpec,
  WithStmt,
  RedirectToIndex,
  misc_end_,
};
// NOLINTEND(readability-identifier-naming)

struct Token {
  TokenKind kind;
  Range range;

  [[nodiscard]] std::string_view On(std::string_view src) const noexcept {
    return range.String(src);
  }
};

struct Node;

template <typename T>
concept IsNode = std::is_base_of_v<Node, T>;

template <typename T>
  requires IsNode<T>
using NodeSpan = std::span<const T* const>;

struct Node {
  Node(NodeKind nkind_) : nkind(nkind_) {}

  const Node* parent;
  Range nrange;
  const NodeKind nkind;

  void Accept(NodeInspector inspector) const;

  [[nodiscard]] bool Contains(const Node* other) const noexcept {
    return nrange.Contains(other->nrange);
  }

  [[nodiscard]] std::string_view On(std::string_view src) const noexcept {
    return nrange.String(src);
  }

  template <IsNode DerivedNode>
  DerivedNode* As() noexcept {
    if constexpr (requires { DerivedNode::kKind; }) {
      assert(nkind == DerivedNode::kKind);
    }
    return static_cast<DerivedNode*>(this);
  }

  template <IsNode DerivedNode>
  [[nodiscard]] const DerivedNode* As() const noexcept {
    if constexpr (requires { DerivedNode::kKind; }) {
      assert(nkind == DerivedNode::kKind);
    }
    return static_cast<const DerivedNode*>(this);
  }

  template <IsNode DerivedNode>
  const DerivedNode* Maybe() const noexcept {
    return nkind == DerivedNode::kKind ? static_cast<const DerivedNode*>(this) : nullptr;
  }
};

namespace nodes {

struct Expr : Node {
  Expr(NodeKind nkind) : Node(nkind) {}
  static bool IsExpr(const Node* n) {
    return NodeKind::expr_begin_ < n->nkind && n->nkind < NodeKind::expr_end_;
  }
};
struct Stmt : Node {
  Stmt(NodeKind nkind) : Node(nkind) {}
  static bool IsStmt(const Node* n) {
    return NodeKind::stmt_begin_ < n->nkind && n->nkind < NodeKind::stmt_end_;
  }
};
struct Decl : Node {
  Decl(NodeKind nkind) : Node(nkind) {}
  static bool IsDecl(const Node* n) {
    return NodeKind::decl_begin_ < n->nkind && n->nkind < NodeKind::decl_end_;
  }
};
struct TypeSpec : Node {
  TypeSpec(NodeKind nkind) : Node(nkind) {}
  static bool IsTypeSpec(const Node* n) {
    return NodeKind::typespec_begin_ < n->nkind && n->nkind < NodeKind::typespec_end;
  }
};

struct DeclStmt : Stmt {
  static constexpr NodeKind kKind = NodeKind::DeclStmt;

  DeclStmt() : Stmt(NodeKind::DeclStmt) {}

  Decl* decl;

  void Accept(NodeInspector inspector) const {
    Inspect(decl, inspector);
  }
};
struct ExprStmt : Stmt {
  static constexpr NodeKind kKind = NodeKind::ExprStmt;

  ExprStmt() : Stmt(NodeKind::ExprStmt) {}

  Expr* expr;

  void Accept(NodeInspector inspector) const {
    Inspect(expr, inspector);
  }
};

struct Ident : Expr {
  static constexpr NodeKind kKind = NodeKind::Ident;

  Ident() : Expr(NodeKind::Ident) {}

  [[nodiscard]] constexpr bool IsComposite() const noexcept {
    return nkind == NodeKind::CompositeIdent;
  }

  void Accept(NodeInspector) const {};

 protected:
  Ident(NodeKind nkind) : Expr(nkind) {}
};
struct CompositeIdent : Ident {
  static constexpr NodeKind kKind = NodeKind::CompositeIdent;

  CompositeIdent() : Ident(NodeKind::CompositeIdent) {}

  Token tok1;
  Token tok2;
};

#include "vanadium/ast/gen/ASTNodes.inc"

}  // namespace nodes

inline void Inspect(const Node* node, NodeInspector inspector) {
  if (inspector(node)) {
    node->Accept(inspector);
  }
}

}  // namespace vanadium::ast
