# bienutil

## Rules

- Never a function-local static of an aggregate type initialised by aggregate initialisation ( `s{}`, `s{ ... }`, `s = { ... }`, `s( ... )`, an array's `{ }` ) where that can throw ( a member which allocates, or whose constructor can throw ); write `static Agg s = Agg{ ... };` or give it a constructor - MSVC 19.16-19.52 never initialises it again after a throw ( github.com/davidbien/compiler_bugs, `msvc/static-aggregate-brace-init-throw` ).
