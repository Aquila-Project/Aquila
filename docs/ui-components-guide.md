# UI components, explained with one window

What the two branches did (`feature/ui-components` and `feature/ui-components-2`), shown by making one new editor
panel from nothing: a Todo list.

The Todo panel is made up. It is not in the repo. The markup below passes `aqlint` and the C++ compiles against the
current headers, so you can follow it for real.


## The idea

Before, a window could be made three different ways: markup, C++ `add_child` + `add_class`, or inline `merge_style`.
You couldn't tell where a window's structure or look lived.

Now every window is exactly three things:

- `todo.aqlayout`: what's in it
- `todo.aqstyle`: how it looks
- a C++ class: what it does (finds elements, fills them with data, connects signals)

Branch 1 built the system that makes this work and moved Console, Game and Build onto it. Branch 2 moved every other
window, made the engine widgets (property grid, inspector, tree rows) build their parts from markup too, let markup
list items (`<Option>`, `<MenuItem>`...), and deleted the old way.


## What we're making

```
+--------------------------------------+
| [ New task          ] [Add] [All v]  |
| +----------------------------------+ |
| | Tasks                            | |
| | [x] Buy milk                 del | |
| | [ ] Call mom                 del | |
| +----------------------------------+ |
+--------------------------------------+
```

A text box, an Add button, a filter (All / Open / Done), and a list of rows. Each row has a checkbox, a name and a
remove button.

Files we'll write:

```
Resources/Engine/UI/Components/card.aqlayout        a reusable box with a title
Resources/Engine/UI/Components/card.aqstyle
Resources/Engine/UI/Windows/todo.aqlayout           the window + its row
Resources/Engine/UI/Windows/todo.aqstyle
Editor/Include/UI/Components/TodoRow.h              what one row does
Editor/Source/UI/Components/TodoRow.cpp
Editor/Include/UI/EditorWindows/TodoWindow.h        what the window does
Editor/Source/UI/EditorWindows/TodoWindow.cpp
```

Plus two lines that register them.


## Step 1: a reusable Card

`Resources/Engine/UI/Components/card.aqlayout`

```xml
<Component name="Card" props="title">
    <View class="card">
        <Label class="card-title">$title</Label>
        <Slot/>
    </View>
</Component>
```

- `<Component name="Card">` makes a new tag, `<Card>`. Nothing shows here. It shows wherever someone writes `<Card>`.
- A component has exactly one root element (here the `View`).
- `props="title"` means a `<Card>` can be given `title="..."`. `$title` is replaced by that value once, when the card
  is built. It never updates after that. A prop nobody gives is empty. `$$` is a real `$`.
- `<Slot/>` is where the children written between `<Card>` and `</Card>` go. One slot at most.
- `id`, `class` and `style` written on a `<Card .../>` land on the card's root `View`.

`Resources/Engine/UI/Components/card.aqstyle`

```css
.card {
    flex-direction: column;
    width: 100%;
    gap: 4px;
    padding: 8px;
    background-color: var(--bg-panel);
}

.card-title {
    font-family: regular;
    font-size: 12px;
    color: var(--text-dim);
}
```

It has the same name as the layout file, in the same folder, so it's loaded automatically with it.


## Step 2: the window's markup

`Resources/Engine/UI/Windows/todo.aqlayout`

```xml
<Import src="../Components/card"/>

<Component name="TodoRow" behaviour="TodoRow" props="label">
    <View class="todo-row">
        <Checkbox id="done"/>
        <Label id="name" class="todo-row-name">$label</Label>
        <Button id="remove" class="todo-row-remove" src="Engine/UI/Icons/trash.svg" tooltip="Remove"/>
    </View>
</Component>

<View id="todo-root" class="todo-root">
    <View class="todo-toolbar">
        <TextInput id="todo-input" class="todo-input" placeholder="New task"/>
        <Button id="todo-add">Add</Button>
        <Dropdown id="todo-filter">
            <Option value="all" label="All"/>
            <Option value="open" label="Open"/>
            <Option value="done" label="Done"/>
        </Dropdown>
    </View>
    <Card title="Tasks">
        <Label id="todo-empty" class="todo-empty">Nothing to do</Label>
        <View id="todo-list" class="todo-list"/>
    </Card>
</View>
```

The order in a file is always: imports, then components, then the one root element.

- `<Import src="../Components/card"/>` lets this file use `<Card>` and loads `card.aqstyle`. The path is relative to
  this file (or a VFS path starting with `/`), with no extension. Imports don't carry over: if `card` imported
  something, `todo` would still have to import it itself.
- `TodoRow` is defined here, not in `Components/`, because only this window uses it. Something more than one window
  uses goes in `Components/`, like `Card`.
- `behaviour="TodoRow"` says which C++ class runs this component. It's a name, matched in step 6.
- `<Option>` fills the dropdown from markup. Other widgets take items the same way: `<Tab>` in a TabView or TabBar,
  `<TreeNode>` in a TreeView, `<Item>` in a ListBox, `<MenuItem>`, `<MenuSeparator>` and `<Submenu>` in a PopupMenu.
- `placeholder` is set from markup too. So are Slider `min max value`, Checkbox/Toggle `checked="true"`, and a few
  others.
- The rows aren't written here. They are data (the tasks), and data that changes always comes from C++. Markup only
  holds things that never change.


## Step 3: the window's style

`Resources/Engine/UI/Windows/todo.aqstyle`

```css
.todo-root {
    flex-direction: column;
    width: grow;
    height: grow;
    gap: 6px;
    padding: 6px;
}

.todo-toolbar {
    flex-direction: row;
    align-items: center;
    width: 100%;
    gap: 4px;
}

.todo-input {
    width: grow;
}

.todo-list {
    flex-direction: column;
    width: 100%;
    gap: 2px;
}

.todo-row {
    flex-direction: row;
    align-items: center;
    width: 100%;
    min-height: 24px;
    gap: 6px;
}

.todo-row-name {
    width: grow;
    font-family: regular;
    font-size: 13px;
}

.todo-row-name-done {
    color: var(--text-dim);
}

.todo-row-remove {
    width: 20px;
    height: 20px;
}

.todo-empty {
    font-family: regular;
    font-size: 13px;
    color: var(--text-dim);
}
```

- A window file without its `.aqstyle` is a lint error (and the build fails on lint errors).
- Rules are global. Every canvas sees every rule. So prefix your classes with the window name (`todo-*`).
- Order: base sheets (`tokens`, `widgets`, `dock`), then component files (`card`), then window files (`todo`). With
  equal selectors the later one wins, so a `todo` rule beats a `card` rule, whatever opened first.
- A style file can pull another one in first with `@import "other.aqstyle";`.


## Step 4: what a row does (a behaviour)

`Editor/Include/UI/Components/TodoRow.h`

```cpp
#ifndef AQUILA_EDITOR_TODO_ROW_H
#define AQUILA_EDITOR_TODO_ROW_H

#include "Aquila/Foundation/Signal.h"
#include "Aquila/UI/Core/Behaviour.h"

namespace Aquila::UI::Core {
class Checkbox;
class Label;
}

namespace Editor {

class TodoRow final : public Aquila::UI::Core::Behaviour {
  public:
	void define_behaviour() override;
	void set_done(bool done);

	Signal<void(bool)> on_done_changed;
	Signal<void()> on_remove;

  private:
	Aquila::UI::Core::Checkbox *m_done = nullptr;
	Aquila::UI::Core::Label *m_name = nullptr;
};

}

#endif
```

`Editor/Source/UI/Components/TodoRow.cpp`

```cpp
#include "UI/Components/TodoRow.h"

#include "Aquila/UI/Widgets/Button.h"
#include "Aquila/UI/Widgets/Checkbox.h"
#include "Aquila/UI/Widgets/Label.h"

namespace Editor {

using namespace Aquila::UI::Core;

void TodoRow::define_behaviour() {
	m_done = get<Checkbox>("done");
	m_name = get<Label>("name");
	auto *remove = get<Button>("remove");
	if (m_done == nullptr || m_name == nullptr || remove == nullptr) {
		return;
	}
	listen(m_done->on_changed, [this](const bool &done) { on_done_changed(done); });
	listen(remove->on_click, [this] { on_remove(); });
}

void TodoRow::set_done(bool done) {
	if (m_done == nullptr) {
		return;
	}
	m_done->set_value_without_notify(done);
	m_name->set_class("todo-row-name-done", done);
}

}
```

- `define_behaviour()` runs once, after the row and everything inside it is built.
- `get<Checkbox>("done")` finds an element by id. It only sees ids written inside `TodoRow`'s own markup. A missing
  id or a wrong type logs one line and returns null.
- Every row has an element with `id="name"`. No clash: each row's `get` finds its own.
- `listen` connects to a signal and disconnects by itself when the row dies. `add_cleanup(fn)` does the same for any
  other cleanup.
- The behaviour lives on the row's root `View`. Remove the view and the behaviour goes with it.
- The window will never touch the row's `name` label directly. It talks to the row through `set_done`, `on_remove`
  and `on_done_changed`: the row's own API.


## Step 5: what the window does

`Editor/Include/UI/EditorWindows/TodoWindow.h`

```cpp
#ifndef AQUILA_EDITOR_TODO_WINDOW_H
#define AQUILA_EDITOR_TODO_WINDOW_H

#include "Core/EditorWindow.h"

namespace Aquila::UI::Core {
class Dropdown;
class TextInput;
}

namespace Editor {

class TodoWindow final : public EditorWindow {
  public:
	explicit TodoWindow(EditorContext &context);

	void define_behaviour() override;
	void update(F32 delta_time) override;

  private:
	struct Task {
		std::string text;
		bool done = false;
		bool removed = false;
	};

	void add_task();
	void refresh();
	void rebuild();

	std::vector<Task> m_tasks;
	bool m_dirty = false;
	Aquila::UI::Core::TextInput *m_input = nullptr;
	Aquila::UI::Core::Dropdown *m_filter = nullptr;
	Aquila::UI::Core::View *m_list = nullptr;
	Aquila::UI::Core::View *m_empty = nullptr;
};

}

#endif
```

`Editor/Source/UI/EditorWindows/TodoWindow.cpp`

```cpp
#include "UI/EditorWindows/TodoWindow.h"

#include "Aquila/Foundation/FrameScheduler.h"
#include "Aquila/UI/Widgets/Button.h"
#include "Aquila/UI/Widgets/Dropdown.h"
#include "Aquila/UI/Widgets/TextInput.h"
#include "UI/Components/TodoRow.h"

namespace Editor {

using namespace Aquila::UI::Core;

TodoWindow::TodoWindow(EditorContext &context) : EditorWindow(context, context.window_layout("todo")) {}

void TodoWindow::define_behaviour() {
	m_input = get<TextInput>("todo-input");
	m_filter = get<Dropdown>("todo-filter");
	m_list = get("todo-list");
	m_empty = get("todo-empty");
	auto *add = get<Button>("todo-add");
	if (m_input == nullptr || m_filter == nullptr || m_list == nullptr || m_empty == nullptr || add == nullptr) {
		return;
	}
	m_filter->set_value("all");
	listen(add->on_click, [this] { add_task(); });
	listen(m_input->on_submit, [this](const std::string &) { add_task(); });
	listen(m_filter->on_changed, [this](const std::string &) { refresh(); });
	rebuild();
}

void TodoWindow::update(F32 delta_time) {
	if (m_dirty) {
		m_dirty = false;
		rebuild();
	}
}

void TodoWindow::add_task() {
	if (m_input->get_text().empty()) {
		return;
	}
	m_tasks.push_back({ .text = m_input->get_text() });
	m_input->set_text("");
	refresh();
}

void TodoWindow::refresh() {
	m_dirty = true;
	Aquila::Foundation::FrameScheduler::get()->request_frame();
}

void TodoWindow::rebuild() {
	std::erase_if(m_tasks, [](const Task &task) { return task.removed; });
	m_list->clear_children();
	const std::string &filter = m_filter->get_value();
	for (Usize i = 0; i < m_tasks.size(); ++i) {
		const Task &task = m_tasks[i];
		if ((filter == "open" && task.done) || (filter == "done" && !task.done)) {
			continue;
		}
		auto *row = create<TodoRow>("TodoRow", *m_list, { .attributes = { { "label", task.text } } });
		if (row == nullptr) {
			continue;
		}
		row->set_done(task.done);
		row->on_done_changed.connect([this, i](const bool &done) {
			m_tasks[i].done = done;
			refresh();
		});
		row->on_remove.connect([this, i] {
			m_tasks[i].removed = true;
			refresh();
		});
	}
	m_empty->set_class("hidden", !m_list->get_children().empty());
}

}
```

What's going on:

- `EditorWindow(context, context.window_layout("todo"))` names the file: `Windows/todo.aqlayout`. You don't load it
  yourself, the panel does (step 7).
- `get("todo-list")` works even though `todo-list` sits inside `<Card>`. Children put into a slot belong to whoever
  wrote them, and `todo.aqlayout` wrote them. The other way round, the window can't see the Card's title label: that
  was written inside `card.aqlayout`.
- `create<TodoRow>("TodoRow", *m_list, args)` builds one row under the list and gives back its behaviour (null if
  something is wrong). The args are what a tag would get in markup: here the `label` prop. `create` without `<T>`
  gives back the root view instead. `create_detached` gives you a `Unique<View>` instead of adding it.
- The `Add` button uses `listen` in C++, not `on-click="..."` in markup. `on-click` and `<MenuItem command="...">` run a
  registered command, and the command must exist BEFORE the file is built, because it's looked up while loading. App
  commands (`EditorModule::register_commands`) qualify. Commands a window adds itself with `add_command` in
  `define_behaviour()` come too late.
- Why `refresh()` instead of calling `rebuild()` right away: the remove button's click would rebuild the list, which
  destroys that very button while its own click is still running. So clicks only mark the list dirty and ask for a
  frame, and `update()` (every frame, before drawing) rebuilds. Rule: never destroy the view whose signal you're
  inside of.
- Rows use plain `connect` instead of `listen`. The rows live inside the window, so they always die before it does,
  and nothing needs disconnecting. `listen` is for signals that might outlive you. (Inside `rebuild`, `listen` would
  also pile up one cleanup per row on every rebuild.)
- The tasks live in the window, so they're gone when the panel closes. Fine for an example.


## Step 6: register both

The markup says `behaviour="TodoRow"`, which is just a string. The loader needs to know which class that is.

In `Editor/Source/Core/EditorWindows.cpp`, `EditorWindows::attach`, next to the other component behaviours (add
`#include "UI/Components/TodoRow.h"` at the top):

```cpp
m_component_behaviours.push_back(m_context.layouts().behaviours().add<TodoRow>("TodoRow"));
```

In `Editor/Source/Core/EditorModule.cpp`, next to the other `m_windows->add<...>` lines (add
`#include "UI/EditorWindows/TodoWindow.h"`):

```cpp
m_windows->add<TodoWindow>({ .id = "todo", .title = "Todo", .icon = "pencil" });
```

### What `Registration` is

`behaviours().add(...)` returns a `Foundation::Registration`. It's a small object that removes what you added when it
is destroyed.

- Keep it alive (here in the `m_component_behaviours` vector) and `TodoRow` stays registered.
- Destroy it, or call `reset()`, and the name is removed. You never write a "remove" call yourself.
- If the name is already taken, you get a warning and a registration that does nothing.
- If the registry is already gone, destroying it does nothing. No crash.
- Rows already built keep their behaviour. Only new ones stop getting it.
- An unknown name in markup is logged, and the component is built without a behaviour.
- A class that needs constructor arguments uses a factory instead:
  `add("TodoRow", [&context] { return std::make_unique<TodoRow>(context); })`.

The point: a plugin keeps its registrations as members, and when the plugin goes away its members die, so everything
it added goes away too.

### Where the loader comes from (services)

There is one `LayoutLoader` per app. It holds the cached files, the behaviour names, the widget tags and the style
list. `UIHost` owns it, and the editor shares it on the app's `ServiceRegistry`:

```cpp
m_layout_service = services.provide<LayoutLoader>(loader);
```

A plugin module added after the editor finds it in its `on_attach(EngineContext &engine)` and registers its own things:

```cpp
auto *loader = engine.get_services().find<LayoutLoader>();
m_rows = loader->behaviours().add<TodoRow>("TodoRow");
```

- `provide` also returns a `Registration`. One provider per type, a second one is refused with a warning.
- `find` returns null when nothing provides it, and only sees modules added earlier.
- Every canvas also holds a pointer to the loader, so a widget gets it with `find_layout_loader(*this)`.
- Not done yet: `EditorWindows::add` (the window type) doesn't return a `Registration`, so a plugin can't remove its
  window type cleanly today.


## Step 7: build and open

```
cmake --preset editor-debug
cmake --build build/editor-debug
```

Run configure again because sources are found with `GLOB_RECURSE`, so new files need it. The build also lints the new
markup (`LintUI`).

Open it from the Window menu (every registered window type is listed there), or with the grid button on any panel's tab
bar.


## What happens when the panel opens

1. `EditorWindows` makes a `TodoWindow(context)`.
2. The loader reads `todo.aqlayout` into a tree and caches it. The `<Import>` reads `card.aqlayout` too. Both style
   files join the style list (base, then `card`, then `todo`) and every canvas reloads it once.
3. The loader builds views from the tree: the root `View`, the toolbar, the dropdown with its three options, then the
   `Card` (its title label with "Tasks", and the slot gets `todo-empty` and `todo-list`).
4. `TodoWindow` is attached to the root view and `define_behaviour()` runs.
5. Each `create<TodoRow>` builds a row from the tree, puts the label in place of `$label`, asks the registry for a
   `TodoRow` (the factory from step 6), attaches it to the row's root and runs its `define_behaviour()`.
6. You close the tab: the root view is destroyed. `TodoWindow` goes first (its `listen`s disconnect), then the views
   under it, each row taking its `TodoRow` with it.


## Things the example didn't need

- Talking to a nested component's behaviour by id: `get_component<TodoRow>("first-row")->set_done(true)` when the
  markup wrote `<TodoRow id="first-row" label="..."/>`.
- `attribute("label")` inside a behaviour reads what its tag was given. Text between the tags is the attribute `text`:
  `<TodoRow>Buy milk</TodoRow>`.
- A component can be rooted in another component (`<Component name="TaskCard"><Card title="Task">...</Card></Component>`).
  Both behaviours stack on that one root view.
- Menus from markup: `<MenuItem command="scene.save"/>` runs a command and shows its title and shortcut;
  `<MenuItem action="rename" label="Rename"/>` does nothing until C++ says what with
  `get<PopupMenu>("menu")->set_action("rename", [this] { ... })`.
- A piece that draws itself or handles keys/mouse its own way is a widget, not a component. You register a tag for it:
  `loader.register_widget("PriorityWheel", factory)`, then write `<PriorityWheel/>`. (The editor does this for
  ColorPicker, RenameField, ChordButton, TransformGizmo and ViewportOverlay.) That one doesn't return a
  `Registration`: the tag stays for good.
- An OS window instead of a dock panel: derive from `WindowBehaviour` (the base `EditorWindow` builds on) and host it in
  a `BehaviourWindow`, which makes the canvas and builds the file into it:
  `std::make_unique<BehaviourWindow>(loader, std::make_unique<ClockWindow>(), 300, 200)`, then `->open(host, "Clock",
  on_closed)`. A `WindowBehaviour` also has `update(dt)`, `overlay_root()` (put popups there) and `close()`.
- From code that isn't a behaviour, name the file too: `loader.create("Components/card", "Card", parent)`.


## Other things the branches changed

- Engine widgets build their parts from component files: PropertyGrid rows (`Components/property_grid`), inspector
  tabs and sections (`Components/inspector`), tree rows (`TreeView::set_row_component(file, name)`), the dock tab
  buttons. Their looks are in `.aqstyle` files now. Such a widget must be inside a canvas when it builds, or it logs
  once and builds nothing.
- Fixed looks widgets used to set in C++ with `merge_style` moved into `widgets.aqstyle`. Values computed at runtime
  (split ratios, scroll thumb size) stay in C++.
- Deleted: `editor_chrome`, `launcher` and `devtools.aqstyle` (split into each window's own file, rules unchanged),
  `EditorWindow::build(View &)`, F5 layout reload. `ui.layout_path` is now `ui.layout_dir`.
- `aqlint` knows `<Import>`, `<Component>`, `<Slot/>`, props, `@import` and the item tags.
- Style snapshot tests dump every computed style before and after moving rules. Same output means nothing changed on
  screen.

Bugs fixed along the way:

- A behaviour disconnecting from a signal that was already destroyed crashed. It checks first now.
- Removing a child while the child list was being changed crashed.
- `<Include src="./x">` could loop forever.
- Two components with the same inner id shared one layout box and were drawn on top of each other. Every view has its
  own now.
- Wrapping rows sized themselves from last frame's width, which could keep a dock panel too wide.
- Changes made while the layout was running were thrown away.
- Popup menus could go off the window. Submenus open on the left when there's no room on the right.
- Folded inspector sections are remembered per entity or asset.
- Viewport toolbars are clipped to their panel.
- Hierarchy rows dim when a parent is hidden.
