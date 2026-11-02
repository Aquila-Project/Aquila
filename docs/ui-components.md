# Aquila UI: windows, components and markup

What the UI system can do now that Plans 1-3 are done, how to use it, and how far it can be pushed.

Short version: every window is three things, a markup file (`.aqlayout`) for the structure, a style file (`.aqstyle`)
for the look, and a C++ behaviour for the data and the wiring. Reusable pieces are components. Widgets take their
items (options, tabs, menu entries...) from markup. One loader serves the whole app and is a service plugins can find.


## 1. The pieces

### Files

- `Resources/Engine/UI/tokens.aqstyle`, `widgets.aqstyle`, `dock.aqstyle`: the base sheets. Every canvas loads them.
  Tokens are the colors and sizes (`--bg-base`, `--accent`...), widgets is every widget's own look, dock is the dock
  space and floating panels.
- `Resources/Engine/UI/Windows/<name>.aqlayout` + `<name>.aqstyle`: one pair per window (editor, settings, launcher,
  build, inspector, hierarchy, content_browser, viewport, console, game, ui_debug, widget_gallery). A window file
  without its style is an aqlint error.
- `Resources/Engine/UI/Components/<name>.aqlayout` + `.aqstyle`: components shared by several windows or widgets
  (property_grid, inspector, overlay, dock_tab_actions, ui_debug_panel).

### Markup basics

```xml
<View id="stats-root" class="stats-root">
    <Label class="stats-title">Scene stats</Label>
    <Button id="stats-refresh" class="stats-btn" src="Engine/UI/Icons/refresh-cw.svg" tooltip="Refresh"/>
</View>
```

- Element = widget type. Attributes: `id`, `class`, `style="width: 20px"`, `src`/`tint`/`uv` for images, `tooltip`,
  `float-attach/float-element/float-parent/float-offset/float-z` for floating views, plus whatever the widget takes.
- Text between the tags goes to the widget (label text, button text, collapsible title).
- `<Include src="other.aqlayout"/>` pastes another file's root.
- Diagnostics are always `file:line:col` and never throw: unknown widgets, bad attributes, unterminated quotes, loops.

### Components

```xml
<Component name="StatRow" props="key value">
    <View class="stat-row">
        <Label class="stat-key">$key</Label>
        <Label class="stat-value">$value</Label>
    </View>
</Component>

<Component name="Card" behaviour="Card" props="title">
    <View class="card">
        <Label id="title" class="card-title">$title</Label>
        <Slot class="card-body"/>
    </View>
</Component>
```

- Written before the root of a file. Used as a tag: `<StatRow key="Lights" value="3"/>`.
- `props` are substituted once, at build, in attribute values and text. `$$` writes a `$`.
- One `<Slot/>` per component: the instance's children go there (`class` on the slot is added to each of them).
- `behaviour="Card"` attaches the C++ behaviour registered under that name to the component's root view.
- A component can be rooted in another component, behaviours stack on that root.
- `<Import src="../Components/inspector"/>` makes another file's components usable (file scoped, not transitive).

### Items (widgets that take children as data)

```xml
<Dropdown>
    <Option value="agx" label="AgX" icon="Engine/UI/Icons/sun.svg"/>
    <Option value="aces" label="ACES fit"/>
</Dropdown>

<TabView>
    <Tab title="General"><Label>Page content, any markup</Label></Tab>
    <Tab title="Advanced"><Label>More</Label></Tab>
</TabView>

<TabBar tab-class="workspace-tab">
    <Tab title="Scene" tooltip="Build the scene"/>
</TabBar>

<ListBox><Item value="a" label="Alpha"/></ListBox>

<TreeView>
    <TreeNode label="Root"><TreeNode label="Child"/></TreeNode>
</TreeView>

<PopupMenu id="main-menu">
    <Submenu id="window-menu" label="Window" icon="Engine/UI/Icons/panel-left.svg">
        <MenuItem command="workspace.reset" icon="Engine/UI/Icons/refresh-cw.svg"/>
        <MenuSeparator/>
        <MenuItem action="open" label="Open"/>
    </Submenu>
</PopupMenu>
```

- `command` gives a menu item its title, its shortcut label and what it runs, from the command registry.
- `action` names an item so code can give it a callback: `menu->set_action("open", [] { ... })`.
- `label` wins over the command's title. A submenu's `id` lands on its PopupMenu, so a behaviour can `get` it.
- Code can still add entries between markup ones: `menu->insert_item(index, text, shortcut, icon, callback)`.
- The loader checks items: which widget takes them, which attributes they take, what they can hold. A misplaced item
  says where it is written and builds nothing. aqlint checks the same table offline.

### Widget attributes worth knowing

- Button `on-click="command.id"`, `src`, `tooltip`.
- Slider `min max value` (any order), Checkbox/Toggle `checked`, TextInput `placeholder`, ProgressBar `value`.
- AssetCard `path type name src`, AssetSlot `accept placeholder`, ColorPicker `color="#cc6633"`.
- PropertyGrid `label-width split`, TabBar `tab-class`, Dropdown `variant chevron placeholder src`, Collapsible
  `variant reorderable collapsible`.

### Styles

- CSS-like: class, id and type selectors, `:hover :pressed :focus :disabled`, variables (`var(--x, fallback)`),
  `@import "x.aqstyle";`, `@media (max-width: N)`, `@container (max-width: N)` (the view's own container).
- Order is fixed whatever opens first: base sheets, then component sheets, then window sheets (by path). Inside that,
  higher specificity wins (id > class > type, a pseudo state adds some), then the later rule.
- A window's sheet loads when its layout is first read and then stays for every canvas. So a rule used by two
  windows belongs in a base sheet, never in one window's sheet.
- `overflow: hidden` clips drawing only, `overflow: clip` clips layout too (children keep their size), `scroll` is
  vertical scrolling.
- `set_hidden(true)` adds the `hidden` class (`display: none` in tokens.aqstyle). Every widget hides that way.

### Behaviours (the C++ side)

```cpp
class Card final : public Aquila::UI::Core::Behaviour {
  public:
	void define_behaviour() override {
		m_title = get<Label>("title");
		listen(some_signal, [this] { refresh(); });
	}

  private:
	Label *m_title = nullptr;
};
```

- `define_behaviour()` runs once, after everything inside the instance was built.
- `get<T>(id)` only sees ids written in this component's own markup, so the same id in many instances is fine.
- `get_component<T>(id)` finds a nested component's behaviour. `attribute(name)` reads what the instance was given.
- `create("StatRow", parent, { .attributes = { { "key", "Lights" } } })` makes an instance of a component this file
  can see. `create_detached(...)` hands it to you for APIs that want a `Unique<View>`.
- `listen` and `add_cleanup` undo themselves when the behaviour dies.
- Windows derive from `WindowBehaviour`: `update(dt)` every frame, `intercept_event(e)` in OS windows,
  `overlay_root()` for popups, `close()`.

### Hosts

- Dock panel: an `EditorWindow` (a WindowBehaviour) registered with `add_window<T>(...)`. The dock builds its file.
- OS window: `BehaviourWindow(loader, std::make_unique<MyWindow>(...), w, h)` then `open(host, title, on_closed)`.
- Anywhere else: `loader.build_file(path, parent, std::make_unique<MyBehaviour>())`. The editor shell is built this
  way into the editor canvas.

### Registries

- Behaviours: `loader.behaviours().add<Card>("Card")`, keep the returned `Registration` alive.
- Widgets: `loader.register_widget("ChordButton", [](std::string_view text, FontAtlas *) { ... })` for widgets that
  need constructor arguments (the editor does this for ColorPicker, RenameField, ChordButton, gizmo, overlay).
- Commands: `context.commands.add({ .id, .title, .run, .enabled })` + `context.shortcuts.bind(id, "Ctrl+K")`.
  Markup then uses them through `on-click` and `<MenuItem command>`.
- The loader itself: `engine.get_services().find<LayoutLoader>()` from any module added after the editor.

### Tooling

- aqlint (`Tools/aqlint`): parses every `.aqlayout`/`.aqstyle` offline, runs in the pre-commit hook and as the
  `LintUI` build target.
- `ShippedResourcesTests`: every shipped file parses without diagnostics, every window has its parts.
- Style snapshots (`--no-skip -tc="style snapshot*"`): a text dump of rects and computed styles per window. Two
  dumps equal means the window looks the same. This is how every rule move in Plans 2-3 was proven.
- F6 reloads every style sheet in place. The Widget Gallery shows every widget with the current theme. The UI
  Inspector (Ctrl+Shift+I) shows any view's tree, computed style and box model.


## 2. Recipes

### A new dock window (editor or plugin)

1. `Resources/Engine/UI/Windows/stats.aqlayout` and `stats.aqstyle`.
2. The behaviour:

```cpp
class StatsWindow final : public Editor::EditorWindow {
  public:
	explicit StatsWindow(EditorContext &context) : EditorWindow(context, context.window_layout("stats")) {}

	void define_behaviour() override {
		m_count = get<Label>("stats-count");
		listen(context().selection.on_entity_created, [this](Entity) { refresh(); });
	}
};
```

3. `module.add_window<StatsWindow>({ .id = "stats", .title = "Stats", .icon = "chart-bar" });`

It gets a `window.open.stats` command, an entry in the dock's editor switcher and in the Window menu (the menu entry
only when the type is registered before the editor UI is built, see Known limits). Commands the window adds with
`add_command` exist while it is open; scoped shortcuts work while the mouse is over it.

### A tool window in its own OS window

Same files, a `WindowBehaviour` instead of an `EditorWindow`, hosted in a `BehaviourWindow`. Settings, Build, the
launcher, the UI Inspector and the Widget Gallery all work this way.

### A list that rebuilds often

Write one row as a component, create it per item from the behaviour. `Behaviour::create` reuses the parsed file and
never touches the style set, so rebuilding on every keystroke (like Settings' search) costs no file reads and keeps
the editor at 0 frames while idle. For trees, `TreeView::set_row_component(file, component)` gives every node a row.

### A form over your data

Put `<PropertyGrid id="grid" label-width="150" split="true"/>` in the markup, then from the behaviour wrap your
struct in a `Reflection::TypeInfo` and hand both to a `ReflectedPropertyGrid`. Edits go back through the setters.
This is how Settings and Build show their forms; the inspector's sections do the same.

### A menu

Write it in markup with `command=` entries. Use `action=` + `set_action` for local callbacks that aren't app
commands, `insert_item` for entries that come from a registry (window types, recent files), a submenu `id` to find
where to insert.

### Restyle a window without touching C++

Edit its `.aqstyle`, press F6. State classes the behaviour toggles (`topbar-btn-active`, `play-tint`,
`launcher-template-selected`...) are just classes, so every state can be restyled too.


## 3. What it opens up

### Plugins get a real UI surface

A module added after the editor finds the loader as a service, registers its behaviours and widgets, and ships its
own `Windows/<name>.aqlayout` + `.aqstyle`. Its windows dock, tab, tear off, appear in menus and get shortcuts like
the built-in ones. That is the plugin story from the product direction: someone who writes a physics engine gets
its panels, inspector sections and debug toggles without touching editor internals. Missing piece for full
independence: plugins still load their files from `/resources`, a per-plugin mount would let them ship UI next to
their library.

### Themes and skins

All colors and sizes go through `tokens.aqstyle`. A dark/light/high-contrast theme is a different tokens file. A
per-project theme (a game's look for the Game view, or a studio's brand) is a token override loaded after the base
sheets. Window sheets can be swapped wholesale the same way because the structure doesn't depend on them.

### Tech artists and tool makers without C++

The structure and the look are already data. Behaviours are the last C++ part, and the spec plans Lua behaviours
next: a `.aqlayout` + `.aqstyle` + `.luau` folder would then be a complete tool. Combined with the commands
registry, a tool could be a menu entry, a panel and a few lines of script. This fits "ease of use first" and "small
kernel plus extension points".

### The rendering-pipeline grid

The product direction wants pipelines composed in a grid-based interface. Nodes, ports, parameter forms and
palettes map well onto components: a node is a component with a slot for its parameter grid, its form is a
ReflectedPropertyGrid over the pass settings, the palette is a component list built from the render feature
registry. The editor for it would be one more window.

### Game UI from the same system

The UI layers already include world-space and screen-camera canvases next to the editor layer. A game menu or HUD
could be written in the same markup, styled by the game's own tokens, and driven by Luau behaviours, so the editor
and the game share one UI language. Needs: loading markup in the player (the loader is engine code already), a game
style set, and input routing to the game canvas.

### A living design system

`Components/` is a UI kit. The Widget Gallery is its catalogue, style snapshots are its visual regression tests,
aqlint is its linter. New components can be added with a gallery entry and a snapshot, and every change to a shared
rule shows up as a snapshot diff before anyone opens the editor.

### Localization

Fixed text lives in markup now. A per-language copy of the layouts (or a string table substituted like props)
would translate the editor without touching C++. Runtime text that comes from data stays where it is.

### Faster iteration

Style edits are live with F6. Layout files are cached by write time, so live reloading of whole windows (rebuild a
window when its file changes) is a small step: the document cache already notices changes, the hosts would need to
rebuild their window.


## 4. How far it can be pushed, and where it pushes back

### Rules the system relies on

- Markup holds structure and fixed text, never changing data. Data goes in through props at build or through the
  behaviour afterwards.
- No structure or styling in C++. The exceptions on purpose: the canvas root fills its canvas (so canvases work
  even without sheets), floating configs some widgets compute at runtime, and runtime sizes (thumbs, swatches, dock
  ratios, popup widths, viewport fits).
- Shared rules go in base sheets, window rules in the window's sheet, component rules in the component's sheet.

### Known limits

- PropertyGrid rows can't be written as markup items: rows are built from a component file and need a canvas, and
  items are applied while the file builds, before it is in one. Rows come from C++ (`add_row`, ReflectedPropertyGrid).
- aqlint only judges item placement where it can know (root, component root, inside items, inside the six engine
  widgets that take items). An `<Option>` inside a plain `<View>` is caught by the loader at runtime.
- The document cache keys on write time in whole seconds plus size: a same-size edit within one second is missed.
- A window `.aqstyle` created after its layout was first read isn't picked up until the layout changes.
- `WindowBehaviour::close()` does nothing in a dock panel.
- The Window menu lists the window types known when the editor shell is built. A type added later (a plugin attached
  after the editor UI exists) gets its command and its switcher entry but no menu entry; the shell would need an
  "add entry" hook for that.
- `find_by_id` ignores id scopes (it finds the first match anywhere below), `get` doesn't. Prefer `get`.
- Inline styles (`merge_style`) beat every sheet. Use them only for runtime values or nothing can restyle the view.
- Text between an item's tags isn't a label (`<Option>A</Option>` warns), labels are attributes.
- The in-canvas UI debug panel exists but nothing opens it yet (no command calls `toggle()`).

### Stress points to watch

- Very long rebuilt lists: components are cheap, but every view is a layout node. Past a few thousand rows a
  virtualized list (build only visible rows) would be the next widget to add.
- Many window sheets: all of them stay loaded once read. Fine for an editor, worth a per-canvas style set if game UI
  ever loads hundreds.
- Precedence surprises: a rule moved from a window sheet to a base sheet loses to every component and window rule.
  Snapshot before and after.

### Feeding it bad or hostile files

What a broken or malicious `.aqlayout`/`.aqstyle` can and can't do, if projects or plugins ever ship their own:

- It can't run code. Behaviours and widgets are looked up by name in registries filled by C++; an unknown name logs
  and builds nothing.
- It can run any registered command through `on-click` or `<MenuItem command>`, `editor.quit` included. If project
  UI files become a thing, commands reachable from untrusted markup should be an allow list.
- It can't hang or crash the loader on purpose: include and import cycles, components that use themselves,
  unterminated markup and non-comment `<!` blocks are reported. LayoutLoader and StyleParser have libFuzzer targets
  (`engine-fuzz` preset) seeded from the shipped files; put any crashing input in `Engine/Tests/Fuzz/Corpus/` and
  it becomes a regression test.
- It can make the UI heavy (huge trees, deep nesting) or ugly. Size limits would be the defence if that matters.
- Paths: `src`, `<Include>` and `<Import>` read through the VFS, so a file can only reach mounted folders.


## 5. Good next steps

1. Lua behaviours (the spec's next step) so a window can be written without C++.
2. Live window reload when a `.aqlayout` changes (the cache already sees it).
3. Per-plugin UI mounts so plugins ship their files next to their library.
4. A theme switch (tokens file per theme) and a token editor page in Settings.
5. Wire the in-canvas UI debug panel to a command, or delete it.
6. A virtualized list widget for long lists (content browser, console, hierarchy of big scenes).
7. Decide what markup from projects may do (command allow list) before game UI loads project markup.
