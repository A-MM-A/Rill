# Folder /programs

- Example programs written in Rill (`.rill` files). Run one with `./rill compile programs/hello.rill`.
- `hello.rill`: the smallest program. `example.rill`: the complete example from `language.md` section 14 (it asks for input).
- `builds/` is created by the compiler: `rill compile` writes the generated C file (`builds/hello.c`) and the executable (`builds/hello`) there. Do not edit these files by hand; they are overwritten on every compile.
