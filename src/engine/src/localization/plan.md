# Localization plan

## Goal

Let games and their plugins define their own localized text without changing Uinta. C++ code gets compile-time checks on message arguments.

The first user is a survival game whose items are defined in Lua, so some keys don't exist when the C++ is compiled.

## Problems today

- **Closed keys**: `getString()` only accepts the engine's `Localization` enum.
- **Crashes**: an unknown key in a YAML file, or an unknown `--locale`, aborts the process.
- **One file**: `FindFile` returns the first match, so a game's `localization/en-us.yml` replaces the engine's.
- **Closed locales**: adding a language means changing an engine enum.
- **No placeholders**: text with values in it can only be built by joining strings, which can't be translated properly.

Only the tests use the current API, so it can be replaced without a migration.

## Scope

| Included | Not included |
| --- | --- |
| String keys with namespaces | Plural rules |
| Several sources, with overrides | Format specifiers, such as `{weight:.1}` |
| Any locale, falling back to `en-us` | Locale-specific number formats |
| Named placeholders | Changing locale while running |
| Compile-time argument checks | Non-ASCII text rendering in `Font` |
| Runtime API for plugin messages | Regional fallback, such as `fr-ca` to `fr-fr` |

`Font` reads text one byte at a time, so most translations won't display correctly until that is fixed separately.

## Design

The code below shows the intended shape, not final signatures.

### Messages

```cpp
inline constexpr Message<> InventoryTitle{"bz:inventory.title"};
inline constexpr Message<Param<"player", std::string_view>, Param<"count", i64>>
    PlayerJoined{"bz:player.joined"};

text->getString(InventoryTitle);
text->getString(PlayerJoined, arg<"player">(name), arg<"count">(clients.size()));
```

These are compile errors:

- A missing, duplicate, or unknown argument
- An argument of the wrong type
- A key without a namespace, checked by a `consteval` constructor

Arguments can be given in any order.

| Parameter type | Accepts |
| --- | --- |
| `i64` | Any integer, except `bool` and character types. Values too large for `i64` are clamped with a warning |
| `f64` | `f32` and `f64` |
| `std::string_view` | Strings. Only used during the call, so temporaries are safe |

Integers and floats never convert to each other. Floats are shown with at most two decimals, without trailing zeros. This is a starting rule until format specifiers exist.

### Text files

```yaml
bz:inventory.title: "Inventory"
bz:player.joined: "{player} joined ({count} online)"
```

- **Keys** are `namespace:name`. The engine uses `uinta:`.
- **Placeholder names** use lowercase letters, digits, and underscores, and start with a letter. `:` is reserved for format specifiers.
- **Literal braces** are written `{{` and `}}`.
- **Quote every value.** An unquoted value starting with `{` is parsed as a YAML map.

Text is parsed into literal and placeholder pieces when loaded. Inserted values are never scanned for placeholders, so a player named `{count}` is shown as written.

### Sources

```cpp
// After constructing Engine, before adding scenes
auto* text = engine.service<uinta::LocalizationSystem>();
Status status = text->addSource(gameResDir / "localization");
```

A source is a directory of `<locale>.yml` files. `addSource()` loads `en-us` and the requested locale.

- **Overrides**: within a locale, later sources replace earlier ones.
- **All or nothing**: if a file can't be read or parsed, `addSource()` returns an error naming it and changes nothing.
- **Missing files**: a source may lack one of the two files. Having neither is an error.
- **Engine text** moves to `res/localization/uinta/`, so a game's own `localization/en-us.yml` can't hide it.

### Lookup

1. The requested locale
2. `en-us`
3. The key itself, with one warning per key

The locale is checked before source order. If a game overrides engine text only in `en-us`, a French player still sees the engine's French text.

### Locales

`Locale` becomes a small type holding a tag such as `fr-fr`. Tags are lowercased, `_` becomes `-`, and only letters, digits, and single hyphens between them are allowed. That also keeps `--locale` from reaching outside a source directory.

An invalid tag logs an error and uses `en-us`.

### Plugin messages

```cpp
text->getDynamicString("core:bucket.contents", args);  // span of {name, i64 | f64 | string_view}
```

Names are checked at runtime. The separate function name keeps C++ code from skipping the compile-time checks by accident.

### Errors

Text problems never stop the process.

| Problem | Result |
| --- | --- |
| Malformed placeholder, non-text value, or key without a namespace | Skip that entry and warn |
| Duplicate key in one file | Keep the first and warn |
| Translation uses a placeholder that `en-us` doesn't have | Load it and warn |
| Placeholder without an argument | Show `{name}` and warn once |
| Argument the text doesn't use | Ignore, because translations may omit one |
| Engine text missing | Log an error and show keys. This currently aborts, even for a headless server that shows no text |

### Validation

The compiler can't read YAML, so tests must compare declarations with the `en-us` text:

```cpp
EXPECT_TRUE(text->validate(InventoryTitle, PlayerJoined).ok());
```

`validate()` checks that each message exists in `en-us` and uses exactly the declared placeholders. It reports every problem at once. Messages left off the list aren't checked.

## Files

Under `src/engine`:

| File | Change |
| --- | --- |
| `include/uinta/localization/locale.h` | Replace the enum with the tag type |
| `include/uinta/localization/message.h` | New: `Message`, `Param`, `arg`, and the compile-time checks |
| `include/uinta/localization/localization.h` | Replace the enum with the engine's own messages |
| `include/uinta/localization/localization_system.h` | New API |
| `src/localization/text_pattern.{h,cc}` | New, private: parsing and formatting |
| `src/localization/localization.cc` | Delete |
| `src/localization/localization_system.cc` | Sources, lookup, and validation |
| `src/engine.cc` | Handle invalid locales |
| `res/localization/en-us.yml` | Move to `res/localization/uinta/en-us.yml` |

The build files, tests, and the readme's `LocalizationSystem` entry also need updating.

## Milestones

### 1. Patterns and locales

Add text parsing, formatting, and the `Locale` type.

**Done when** tests cover escapes, malformed text, values containing braces, number formatting, and invalid locale tags.

### 2. Typed messages

Add `message.h`.

**Done when** `static_assert` tests show that valid calls are accepted and each kind of invalid call is rejected. The checks are exposed as a trait, so tests don't need code that fails to compile.

### 3. Localization system

Add sources, fallback, plugin messages, and validation. Remove the old enum and update the engine.

**Done when**:
- A test source adds keys and overrides an engine key.
- Tests cover every row of the errors table.
- An unknown or invalid `--locale` starts in `en-us`.
- All existing tests pass.

### 4. Use it in the game

Install this version into Blocky Zombie, add a source, and declare one message with arguments. This happens in that repository, after the Uinta change is reviewed.

**Done when** the game shows or logs its own text without any change to Uinta.

## Risks

- **Hard-to-read template errors**: `getString()` uses `static_assert` with plain messages, such as "Missing an argument for this message".
- **Threads**: add all sources before other threads read text. The record of warnings already given needs a lock, because `getString()` is `const` and may be called from several threads.
