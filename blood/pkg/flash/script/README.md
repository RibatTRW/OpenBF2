# The menus' script machine

`flash.script` runs the script language of the Flash menus as the C++ player does
(`gameswf_action`, `gameswf_string` and `gameswf_timers`). This page is what the packages that offer
functions to script write against. `new XML` and `new XMLNode` are not ported: they stop the
program, and the stop names `frontier_xml_new` or `frontier_xml_node_new`.

## One function the game offers

```blood
fn get_frame_label<H: Storable>(
    mut m: flash.script.Machine<H>, call: flash.script.Call, mut result: flash.script.Value,
) {
    let key = flash.script.arg_text(m, call, 0)
    let said = flash.script.ask(mut m, "ISwiffHost.localise", [.Text(key)])
    result = .Text(flash.script.data_text(said))
}
```

- **Name.** `offer(mut m, "bf2.Logic", "getFrameLabel", get_frame_label)` in the folder's
  `offer_all` puts it at `_global.dice.bf2.Logic.getFrameLabel`. `new_machine` calls the three
  `offer_all`.
- **Arguments.** `call.args` holds `fn.arg(0)` onward, `call.args.len()` is `fn.nargs` and
  `call.this` is `fn.this_ptr`. `arg_text`, `arg_number`, `arg_whole` and `arg_flag` convert as
  `to_string`, `to_number`, `toIntTruncate(to_number())` and `to_bool`. Past the count they read what
  lies below the arguments, as `fn.arg(n)` does; `arg` gives `Undefined` there. Ask `call.args.len()`
  first where the C++ asks `fn.nargs`.
- **Answer.** `result` starts as `Undefined`. Where the C++ writes no result, write none.
- Every function carries `<H: Storable>`; without the bound the checker answers `view_escapes`.

## Calling the game

`ask(mut m, "Interface.method", args)` is the only way out of a native, whatever the C++ class is:
`ISwiffHost`, `VideoSettings`, `ProfileManager`. The rules are the same for every caller, because
both sides of a comparison log these calls:

- the name is the C++ class and method, as written in its header;
- the arguments are the C++ ones in order, without out parameters;
- the answer is the return value; with out parameters it is a list of the return value followed by
  each out parameter in order;
- `Whole` is any integer or enum, `Number` any float, `Text` narrow and wide text, `List` a list or
  a struct's fields in declaration order, `Nothing` a null pointer or no value.

`data_text`, `data_whole`, `data_number`, `data_flag`, `data_at` and `data_len` read an answer.

What the C++ keeps in static variables goes into the folder's own `State`: `m.player`, `m.game` or
`m.match_menu`.

## The side that answers

`new_machine(host, answer)` takes the state behind the host interface and one function that serves
every call: `fn answer(mut m: Machine<Menu>, what: str, args: Vec<Data>, mut answer: Data)`. It
matches on `what` and may call back into script with `call_function`. A test passes a recorder; see
`script_tests.blood`.

## Building answers

`new_object`, `new_list`, `new_words` (the menus' String object, holding wide text), `push`,
`set_member` and `get_member` act on objects. `begin_rows`, `begin_row`, `push_wide`, `set_total`
and the rest of `call.blood` are the C++ `ListResult`. `disable_control` is
`disableAuthoredControl`. `target(m)` is `fn.env->get_target()`.

## Dropping what is unused

The C++ counts references and drops an object with its last one. Here `drop_unused` finds what nobody
refers to; things that only refer to each other stay, as they do there.

- The player calls `tidy` once a frame, which drops only when enough is new, and `drop_unused` before
  `key_event`, so that a listener nobody keeps is not told about the key. Both do nothing while a
  script runs.
- `hold` every `Value` kept outside the machine between scripts, such as a clip's event handler, and
  `release` it when it is replaced. What a native keeps only until it returns needs neither.
- A new clip is held from the start: `release(mut m, .Object(clip))` when it leaves the movie.
