# Drop Suite Style Guide

Design decisions to remember across the Drop Suite modules, written for humans and AI agents working with this module. This document makes some assumptions about the use of Opera theme and Design Tokens module. AI agents should stick to these decisions or conventions as much as possible. 

## Theming Strategy

Drop Suite is **theme-agnostic**. All styling lives in the modules themselves,
not in a dedicated theme.

- **Shared styles** go in `drop_suite.css` — nav, priority colors, section headers,
  page actions, settings cards, CSS custom properties. This file is loaded on
  every page where drop_suite is active.
- **Module-specific styles** go in each module's own CSS file (e.g.
  `drop_tickets.css`, `drop_crm.admin.css`) and are loaded via `#attached` only
  on that module's pages.
- **No Drop Suite theme.** The Dropper theme was an early experiment (March
  2026, forked from Tatsu) and is no longer used or developed. Drop Suite looks
  better in established themes that have solid typography, form styling, and
  table defaults out of the box.

**Where to put new CSS:**
- If it applies to multiple modules (e.g. a new utility class, a shared
  component) → `drop_suite.css`.
- If it only applies to one module's pages → that module's CSS file.
- Never in a theme. Drop Suite should work with any well-built Backdrop theme.

### Recommended theme: Opera (never required)

- **Opera 2.x with the Design Tokens module is the recommended and tested
  theme.** Drop Start recommends it during setup, and every Drop Suite dev site
  runs it.
- **Drop Suite must not depend on Opera or on Design Tokens.** Every page must
  work and look reasonable on any well-built Backdrop theme. Never target
  Opera's class names or its `--color-*` variables in Drop Suite CSS.
- **When a page looks wrong in Opera**, first decide whether the fix belongs in
  Drop Suite (our markup or CSS) or in Opera (a general theme bug). Opera fixes
  go to the Opera repo, not into Drop Suite CSS.
- **Colours come from Drop Suite's own palette**, not from the theme (see
  *Use of Color*). With Design Tokens enabled, Site Architects can change the
  palette on the theme's Design Tokens page, in the "Drop Suite" group.

## Density and use of space

Drop Suite is a working tool — people live inside these forms and tables
every day. Design for **scannability and density**, not for marketing
polish. Default theme padding is tuned for content pages and looks
loose and wasteful inside a working UI.

**Apply everywhere — forms, tables, cards, sidebars, list pages:**

- **Make good use of horizontal real estate.** Put short related fields
  side-by-side (e.g. start date + end date, first name + last name,
  label + machine key). Don't stack every field in a full-width column
  just because it's the default — that forces excessive scrolling and
  wastes the right half of the page.
- **Tighten vertical rhythm.** Reduce default margin/padding on form-items
  and table cells embedded in admin surfaces. Aim for rows that read
  as one continuous list, not as isolated blocks.
- **Cap field widths to fit their content.** A 24-char label doesn't
  need a 60-char input. Use `#size` on textfields and `max-width` on
  the rendered input to prevent them from stretching across the page.
- **Columns should be only as wide as they need to be.** Give narrow
  columns (checkboxes, icons, short keys) explicit widths so the
  browser doesn't stretch them to fill available space.
- **Status / meta labels render inline**, not stacked below the element
  they annotate. "In use", "Required", "Read-only" all belong next to
  the control, not under it.
- **Stay within the page's max-width.** Narrow pages (settings, entity
  views) use the configured narrow width — don't break out of it for
  a single wide table. Tighten the content instead.

When in doubt, compare against the Opera theme's default form and ask:
*"could this fit twice as much information on the screen without
feeling cramped?"* If yes, tighten it. If no, leave it.

**Reference example:** the primary-navigation admin form at
`/drop/settings/navigation` is a good worked example of these principles —
a drag-reorder table with inline fields (label, icon, path, hide, delete)
packed into one tight row per nav item, narrow column widths for the
checkbox and icon fields, zero margin on form-items, and a short bullet
list above the table instead of a prose intro. When building a similar
management UI, open that page first and mirror its density.
See `drop_suite.nav_admin.inc` in this module.

## Screens: not for phones

Drop Suite is a desktop tool. It is not built for phones and we don't test on them. Laptops and iPads (about 1024px wide and up) must work well: on screens narrower than 1200px the side menu starts collapsed to icons.

## App layout

Drop Suite pages use the **Drop Suite app** layout template (`drop_app`): the Drop Suite nav in a left rail (region `rail`), the page in the middle, an optional right sidebar (region `sidebar`, Drop Docs puts its book navigation there). Both sidebars collapse; each person's choice is kept in their browser. The site-wide setting *Navigation* at `drop/settings/base` (`drop_suite.settings:nav_position`) switches between **Side menu** (the rail; content left-aligned, full width) and **Top bar** (the rail drawn as a bar across the top; content centred). The markup is the same for both, so Site Architects keep one layout. The website header (`system:header`) and "Powered by" footer stay in the layouts but only show to visitors who are not logged in. Rail colours are the tokens `--drop-rail-bg` and `--drop-rail-text`. The older `drop_suite` template is still available for sites that chose it.

## Navigation

Four layered surfaces. Order from site-wide to page-specific:

1. **Primary nav** — site-wide sections (Dashboard, CRM, Tickets, Time…).
2. **Section nav** — sub-items within the current primary section (People, Organizations, To Do…).
3. **Local Tasks** — alternate views of the current page (View / Edit / Delete).
4. **Action Bar** — verbs acting on the current entity (Renew, Record payment, Cancel…). See *Action Bar* section below.

Each surface sits directly below the next broader one in the layout (primary → section → tabs → action bar → page title → content). Status messages sit just above the page title, and Local Actions ("Add task") on the right of the section nav (below the title on pages without one), so neither pushes the primary nav down the page.

**Drop Suite is its own section of the site.** The site's main menu (the theme's menu bar) has one link into Drop Suite. Once inside, on every `/drop/*` page and on Drop Docs pages, the main menu is gone and the Drop Suite primary nav takes its place. The nav's last item, "Website" (`<front>`, after Settings and a divider, hidden automatically when the front page is itself a Drop Suite page), leads back. It is last on purpose: at the top it was clicked by mistake when people meant to go to the Drop Suite home; the site logo does too. Drop Suite never adds its nav to other layouts by default: the Drop Start home page step offers it, unticked, for sites used mainly as a work tool. The `drop_pages` and `drop_docs` layouts therefore have no `system:main-menu` block.

**Sites used only for Drop Suite.** The setting *Use this site only for Drop Suite* (`drop/settings/base`, `drop_suite.settings:drop_only`, off by default) is for sites without a public website: `/` is Drop Suite, the Website link is gone, logging in leads to `/drop`, and a visitor who opens a page they may not see gets the login form and then that page. Modules need no code for this: it works for the menu item's access callback and for `backdrop_access_denied()`. Addresses that other services call must stay open to visitors in their access callback and check their own token.

**Breadcrumbs are not a navigation surface.** The Drop Suite layout has no
breadcrumb block. Entity forms and pages still set a breadcrumb with
`backdrop_set_breadcrumb()` (see *Entity Edit Forms*), so sites that place a
breadcrumb block, or use another layout, get a sensible trail.

**Primary nav** (`drop-nav` block from drop_suite):
- Modules register links via `hook_drop_nav_links()` returning `title`, `path`,
  `permission`, `weight`, and optional `icon`, `separator`, `separator_after`
  and `visible`.
- Right-side extras (e.g. notification bell) via `hook_drop_nav_extras()`.
- Rendered as `<nav class="drop-nav">` with flex layout, centered anchors.
- Rendered as a full-width bar in `--drop-nav-bg`, flush under the site header (it replaces the main menu). The active link (`drop-nav-active` class) is a pill in `--drop-nav-text`.

**Section nav** (`drop_section_nav` block from drop_suite):
- Per-module sub-navigation based on the second URL segment (e.g. `drop/tickets/*`).
- Modules register links via `hook_drop_section_links($section)` returning
  `title`, `href`, `weight`, optional `badge`, `admin_only`, `active_paths`, `pinned`.
- Badges render as `<span class="drop-snav__badge">` — used for counts (flagged,
  unread, etc.).
- Pinned reports automatically appear in section nav at weight 50+.
- Links are centered, like the primary nav. Active links get bottom border; admin-only links render smaller and gray.

**Local Tasks** (`MENU_LOCAL_TASK`):
- Use for standard Backdrop **View / Edit / Delete** tabs on entity view pages, and for admin sub-pages (Settings, Field UI, etc.) under a section root.
- A local task is an alternate **view** of the current thing — a different rendering of the same subject.
- Do NOT use `MENU_LOCAL_TASK` for verbs or actions (Renew, Cancel, Record payment, Send email, Extend due date). Those go in the **Action Bar**.
- The tabs bar renders directly below Section nav, above the page title. This positioning is seeded by `drop_suite_install` and maintained by `drop_suite_update_1204`.
- Use Backdrop's conventions. Content editors coming from other Backdrop sites should recognise the View/Edit tab pattern immediately.

**Local Actions** (`MENU_LOCAL_ACTION`):
- Use for user-facing "Add new X" links on listing pages (e.g. "Add person" on the People view). Declare them the Backdrop way: a `MENU_LOCAL_ACTION` menu item, or an entry in `$data['actions']['output']` from `hook_menu_local_tasks_alter()` when the action belongs on several pages or points outside the section (see `drop_tickets_menu_local_tasks_alter()`).
- Label them "Add <thing>", sentence case, no "+" prefix and no "New".
- **They render as buttons on the right of the section nav**, the same spot on every Drop Suite page. The first is the solid primary button; any further actions are outline buttons. Drop Suite does this centrally (`_drop_suite_section_nav_actions()`): modules never add the button themselves.
- On wide screens (narrow page width + 400px or more) the buttons hang just outside the right edge of the section nav, so the links stay centred and use the full narrow width. Below that, links and buttons share a line when they fit; when they don't, the buttons move to their own line above the links, centred. A section with buttons but no links centres them by default. On the Dashboard and Bulletin history page, keep **Add bulletin** at the upper right even when there are no section links.
- **A button with a menu** is for variants of the same thing: "Add ticket" with Milestone and Discussion behind a small arrow. Give the action's `#link` a `more` array of links (`title` as a noun, `href`). A click on the button itself still does the common thing. The variants also go in the Add menu, because the arrow only shows in the section nav. Use it instead of asking people to add one thing and then change its type.
- An action can still do something on the page: Drop Files' "Upload files" links to the upload page, and on the file list its JavaScript opens the drag-and-drop zone instead.
- On a page without a section nav (or a layout without the section nav block), they stay in the `action_links` page component just below the page title.
- `hook_drop_section_nav_extras($section)` is for tools on the right of the section nav, not for "Add" buttons.
- Don't build an "Add …" link or button into the page output ("+ Add task" above a table, an action bar "Add" on a list page). The Action Bar is for verbs on one item (Edit, Renew, Delete); an "Add" on a list is a Local Action. Links inside an item's own page, such as "+ Add activity" in a contact's Activities section, are part of that content and stay.

**Customize menu** (Site Architects only): the last item of the Drop nav, a sliders icon (not the gear, which is Drop settings) with the label "Customize menu" in the side rail (a quiet icon with a tooltip in the top bar), linking to `drop/settings/navigation`. It is shown only to people with `administer site configuration` and is never part of the saved order. Admin shortcuts of this kind go at the bottom of the rail, are muted, and are visible only to people who can use them. The settings page has a Drop Help panel and a guide page ("Customizing the menu") saying that the order is the same for everyone.

**The account menu** (`_drop_suite_render_account_menu()`): the person's name, pinned to the bottom of the side rail (right end of the top bar), opening to **My settings** (their account form, returning to the page they came from) and **Log out**. It is on every Drop Suite page for everyone who is logged in, is not part of the saved menu order and can't be hidden. When a page or an email tells people where to change a personal setting, name this menu. Only add entries about the person's own account.

**A person's own account pages** (`user/N` and below) keep their Backdrop address but use the Drop Suite layout, for people who can open at least one Drop Suite page. Other people's accounts keep Backdrop's own look. The tabs say **Profile** and **My settings**. The settings form has fixed sections, most wanted first: Email notifications, Sign-in, Region and language, Display (`_drop_suite_account_form_process()`); any other fieldset becomes a section after those, never a tab. It is drawn as a settings list (see *Personal settings* under Settings Pages). A module that adds a personal **email** choice should have its fieldset added to the Email notifications list there. Saving and Cancel lead back to the page the person came from, or to `/drop`.

**The Add menu** (`hook_drop_quick_add_links()`): the "add something from anywhere" door, a button labelled **Add** in the Drop nav bar, left of the bell. A list's own Local Action button is for adding where you are; the Add menu is for adding from any page, so both show.

- The Add button keeps the nav's outline colours but takes its corners from buttons: `border-radius: var(--button-border-radius, 0.25rem)`, so it follows Opera's button radius and any change made in Design Tokens.
- A module offers its creating pages as entries (`title`, `path`, optional `query`, `icon`, `permission`, `weight`). Titles are nouns ("Task", "Person"), because the button already says "Add". Access comes from the target page; add `permission` for entries that need an extra one.
- A login account is a **Colleague**; "Person" always means a CRM contact (see "Words for people and teams").
- Site Architects reorder, rename, hide and add their own at `drop/settings/quick-add` (config `drop_suite.quick_add`). Never put "Add …" shortcut buttons on a settings page: add an entry instead.
- Keep the list short (about ten). Admin-only entries (Colleague, Board) carry a permission.

**Add forms in a modal** (`hook_drop_modal_paths()`): a module lists its "Add" page paths (for example `drop/tickets/add`) and the Add menu and the section nav "Add …" buttons open that form in a modal (core dialog, `drop_suite_modal_link_options()`). In the modal the form saves by AJAX: errors show in the modal, a successful save reloads the page the modal was opened from, where the form's own message ("Ticket … saved.") shows. A Cancel link in the form's actions becomes a Cancel button that closes the modal. The page still works on its own. Only list forms that have been checked in a modal (rich editor, file uploads, autocomplete).

**Admin path nesting.** When a module presents itself as a sub-section of a
parent module in section nav, its admin paths should live under the parent's
URL namespace (e.g. `drop/crm/events/*` for Drop Events since Events appears
in CRM's section sub-nav; `drop/crm/memberships/*` for drop_crm_membership as
a submodule of Drop CRM). This keeps section detection aligned with the user's
mental model — the parent submenu persists across sub-section pages
automatically, no special-casing needed in `_drop_suite_get_section()`.
Public-facing routes for the same module are exempt and go wherever they read
best (e.g. `/events/{title}` for public event nodes).

## Words for people and teams

- **Team** means only a project's team (Drop Teams): its members and project leads. Never use it for everyone on the site.
- **Colleague** is anyone with a Drop Suite login (the role with machine name `team_member`, labelled Colleague). Plural "colleagues"; for everyone at once say "everyone" or "your organisation".
- **Project Manager** is the role for people who manage all projects (machine name `project_manager`). **Project lead** is someone who runs one project in Drop Teams (stored as `manager`). Don't write "manager" alone for either.
- **Directory** is the page listing colleagues (`drop/directory`; the old `drop/team` redirects there).
- **Profile** is what a colleague tells the others about themselves (`drop/directory/{uid}`, when *Colleague profiles* is on in `drop/settings/base`). **My settings** is how the site behaves for you. Link a colleague's name with `drop_suite_profile_name_link()` (plain text while profiles are off), never to `user/{uid}`. Empty fields are not shown, and an account's email address stays hidden until its owner shows it.
- **Person** and **People** are CRM contacts (`drop/crm/people`), never login accounts. **Member** means a membership (Drop CRM, Membership Entity) or a member of a project team.
- **Anyone** is the ticket assignee choice that leaves a ticket to whoever picks it up (stored as `assignee_mode = 'team'`).
- Change labels, never machine names: role, permission and stored values keep their old `team` names.

## Action Bar

Per-entity verbs — things you *do to* the entity, not alternate views of it. Examples: Renew a membership, Record a payment, Send an email, Extend a due date, Cancel an order.

**Rendering** — call `drop_suite_page_actions(array $links)` near the top of the entity view page's render output. Returns a `<div class="drop-page-actions">` containing pill-styled links. Placed at the very start of `$output`, above the first section heading.

```php
$actions = array();
if (user_access('manage drop_crm_membership')) {
  $actions[] = l(t('Renew'), 'drop/crm/memberships/' . $membership->mid . '/renew');
  $actions[] = l(t('Record payment'), 'drop/crm/memberships/' . $membership->mid . '/payment/add');
}
if (user_access('cancel drop_crm_membership')) {
  $actions[] = l(t('Cancel'), 'drop/crm/memberships/' . $membership->mid . '/cancel');
}
$output['actions'] = array(
  '#markup' => drop_suite_page_actions($actions),
  '#weight' => -100,
);
```

**Routing** — the underlying paths (`/renew`, `/cancel`, etc.) are still menu items, but declared as `MENU_CALLBACK` (no tab, no action link) since they're invoked exclusively from the action bar. Keeping them routable lets modules cross-link to specific actions.

**Variants:**
- **Person contacts in Drop CRM** embed the action bar inside a richer "hero" block (`_drop_crm_contact_hero`) that also renders name, rating, tags, and job title. That's a decorative wrapper — the action bar below the hero still uses the same pill styling.
- **Org / household contacts** use a plain `drop_suite_page_actions()` call with Edit and Delete links.

**When NOT to use the action bar:**
- Alternate views of the entity (→ Local Tasks).
- "Add new X" on a listing page (→ Local Actions).
- Site-wide or section-level navigation (→ Primary nav / Section nav).

**Existing usage:** Drop CRM (org/household contact view pages), Drop Tasks (list page), DropGoals (history page), Drop Tickets (ticket list shortcut buttons). New entity view pages should follow the same pattern.

## Tables

- Build tables with `'#theme' => 'table'` render arrays, not raw HTML.
- Striped rows via `tbody tr:nth-child(even)` with light background (`#f7f8fa`).
- Priority row classes from drop_suite: `tr.drop-priority-critical` (red tint),
  `tr.drop-row-overdue` (red), `tr.drop-row-due-soon` (orange).
- Priority cell classes: `td.drop-priority-critical` through `td.drop-priority-none`
  with centered bold text and colored backgrounds.
- Reviewed/done rows: `tr.drop-tickets-review-row--done` with `opacity: 0.3` and
  strikethrough.
- Hot/warm status rows (CRM clients): light red (`#fef2f2`) and light yellow
  (`#fffbeb`) backgrounds.

### Compact admin tables

Tables embedded inside settings forms (activity types, status editor,
matching rules, etc.) must be **compact** — themes' default cell padding
is sized for content pages and looks loose inside a fieldset. Standard
compact styling:

- `border-collapse: collapse; font-size: 0.9em;`
- Cell padding `0.25rem 0.6rem` (about a third of the theme default).
- Zero margin on `.form-item` inside cells (`margin: 0; padding: 0;`)
  so inline form fields don't inflate row height.
- Explicit column widths on narrow columns (checkbox columns ~6rem,
  key/ID columns ~8rem) — prevents the browser from stretching them
  to eat wide empty space.
- Status labels (e.g. "In use" for rows that can't be deleted) render
  inline as muted italic text, not as a `#description` under a disabled
  checkbox — descriptions stack vertically and blow the row height up.

## Filters

GET-based filter forms with instant submit on select change.

**Standard pattern:**
```html
<form method="get" action="..." class="drop-tickets-filter-form">
  <select name="status" onchange="this.form.submit()">...</select>
  <select name="pid" onchange="this.form.submit()">...</select>
  <input type="search" name="search" placeholder="Search...">
  <button type="submit">...</button>
</form>
```

- Wrap in `<div class="drop-tickets-filter-row">` alongside mode buttons and badges.
- Options that change how a list looks rather than which items are in it (Show subtasks, Show tags) go in a **Display** menu (`_drop_tickets_display_menu_html()`), not as separate checkboxes or toggles in the filter row. It shows a count of options switched on; each option is a link that flips it and keeps the filters. A page with only one such option can keep a single toggle button. Build it from a plain button and list, never `<details>`: themes style `details` and `summary` as collapsible fieldsets (Opera adds its own triangle and an uppercase header), which fights a small button. Without JavaScript the options show as a plain list.
- Status dropdown uses `<optgroup>` to organize: default "Active" option, then
  "By status" group, then "Other" group (All tickets, Imported, Discussions).
- Default select option uses em-dash format: `— All projects —`.
- Filter by tag, or by any other list that grows (projects, people, types): a dropdown, never a row of links or pills. A row of choices only suits a short fixed set, and tabs already cover that. Drop CRM's Tag Filter and Review pages use `drop_crm-filter-row`, `drop_crm-filter-form` and `drop_crm-filter-select` with `?tag=<tid>`.
- Active tag filters show as a dismissible badge with `×` to clear.
- Filter by person without a dropdown: a **My tickets** tab (`?assignee=me`, so one link works for everyone) and names in the Assignee column that link to that person's tickets. The active filter shows as an "Assigned to …" badge with `×`. Use `me` rather than a uid for the viewer's own link, so the tab lights up.
- Hidden inputs to preserve persistent filters (e.g. tag filter kept across
  status changes).
- Shared helper `_drop_tickets_status_select_html($selected)` builds the status
  dropdown for pages that share the same filter set (Review, Stale).
- All tickets shows a compact **Needs triage** count alongside its filters for
  ticket administrators and project managers when the configured triage
  project has active tickets. The count links to that project's active list.

**Sort order** — a list that can be ordered more than one way offers a **Sort** dropdown, not a separate page per order (the old Recent page became the "Recently active" sort on All tickets).

- It comes **first** in the filter row, before the filters, because it changes the order rather than which items show.
- It looks different from the filters so it isn't mistaken for one: a sort icon (`icon('sort-descending')`) joined to the select, in the highlight background with a primary-coloured border and bold primary text. No "Sort:" label; the icon and the colour say it, and the `title` and `aria-label` carry "Sort order".
- Options name the order in plain words ("Recently active", "Priority"), and the default is the order most people want. It's a `?sort=` query value that the other filters, saved views (Project Mode) and edit and delete return links keep.
- Drop Tickets: `drop_tickets_list_sort_options()`, `drop_tickets_list_sort_param()`, classes `drop-tickets-sort` and `drop-tickets-sort-select`. A list where the order is fixed (Stale, Review) has no Sort dropdown.
- A list that is a Views table already sorts by its column headers (`?order=<field>&sort=asc`). Its Sort dropdown sets those same values instead of a `?sort=` of its own, so the headers and the dropdown always agree. Set the table's "Override normal sorting" option, or the view's own sort still comes first. Drop CRM People: `drop_crm_people_sort_options()` ("Name", "Longest without contact"), classes `drop_crm-sort` and `drop_crm-sort-select` (the old Last Contact page became this sort).

## Landing Pages for Modules

Each module's main page follows a consistent structure:

1. **Page title** via `backdrop_set_title()`.
2. **Attached CSS** for the module.
3. **Filter bar** (if applicable) — status, project, search, toggles.
4. **Project Mode button** (tickets) — enter/exit to freeze filters with a
   persistent back-link on each item.
5. **Content area** — table, list, or summary depending on the module.

The section nav block (placed in the layout) provides sub-page links automatically.

| Module      | Landing path    | Content style                          |
|-------------|-----------------|----------------------------------------|
| drop_tickets | drop/tickets    | Filter bar + paginated table (25/page) |
| drop_crm     | drop/crm        | Redirects to People (`drop/crm/people`): Sort + paginated table (50/page) |
| drop_tasks   | drop/tasks      | Filter tabs + themed task list         |
| drop_time    | drop/time       | Date nav + timer + daily entry list    |
| dropgoals   | drop/goals      | Goal cards with completion rates       |
| drop_dashboard | drop         | Layout of blocks (see Dashboard)       |
| drop_docs    | drop/docs       | Document list                          |

## Dashboard (the `/drop` landing page)

The dashboard is a layout of blocks, not a page callback. Rules for anything that appears on it:

- **A section is a block, owned by the module whose data it shows** (`hook_block_info()` in that module, for example Drop Tickets' "My tickets"). A module that is off offers no block, so don't add `module_exists()` sections to the dashboard page callback. The page callback (`drop_dashboard_page()`) adds only recent team updates and the account and settings links; every other section is a block.
- **`/drop` has its own layout, `drop_dashboard`**, seeded with `_drop_suite_setup_app_layout()` (the same chrome as `drop_pages`) in `hook_install()` and an update hook. Site Architects add, remove and reorder blocks in the Layout UI; don't build a settings form for that. The seed only runs when the layout is missing, so a Site Architect's changes are never overwritten, and it only places blocks of modules that are enabled. A layout that matches a `/drop` path by its own path setting wins over `drop_pages` (`drop_suite_layout_load_by_router_item_alter()`).
- **Shape of the page: a summary band, then even columns.** The app layout has a full-width `summary` region and `column_1` to `column_3` regions. Empty columns are left out, so two filled columns share the width in halves and three in thirds. Blocks in a column are cards (white, thin border, light shadow) on a tinted panel (`--drop-bg-subtle`), so sections stand apart from the page. Lists and tables don't read well stretched across the full width: put them in a column, and keep only tiles and similar compact bands in `summary`. Personal blocks go in the first columns (tickets and notifications, then tasks and activities), organisation-wide ones after (calendar, milestone progress). A card has a coloured title bar, set with `--drop-card-color` on the block's class (`.block-<module>-<delta>`), so each kind of work keeps its colour.
- **Same arrangement for everyone, own content for each person.** Personal blocks ("My …") show only the viewer's work. Summary and progress blocks count only what the viewer may see: every query uses the `drop_ticket_access` tag, or the module's own access check.
- **Personal means assigned or created, never everyone's.** A block that says "my" must filter by the viewer (assignee, or creator where there is no assignee, as Drop CRM activities).
- **Blocks that have nothing to say stay empty** (return `array()` from `hook_block_view()`), like Notifications; blocks that are a list say so in a line when empty ("Nothing is assigned to you right now."), because an empty box looks broken.
- **Lists of a person's work use `drop_suite_work_list()`** (title link, due date in red when overdue, "Mark done", an empty line), so "my tasks" and "my activities" look alike. It needs no CSS from the module.
- **Each block has a "show N" setting where it is a list, and links to the full list when there are more.** Default 10; 0 shows all.
- **Bulletins** go in the organisation column. Keep the small bold title, author, date and audience badges on one wrapping line. Put the native “Read more” control at the right of the summary. Expand the text flush with the summary, without a nested panel or a repeated opening paragraph. Use the same cards on the history page. The dashboard shows five by default and links to history when more are visible. Pinned bulletins come first, in both places, with a **Pinned** badge beside the audience badges. The primary nav keeps **Bulletins** available even when the feed is short or empty. Keep reaction buttons visible and expose each button’s pressed state. Show **Add bulletin** as a primary local action at the upper right, above the page title, matching **Add ticket**. People who can post see it even before the first bulletin.
- **Organisation-wide blocks follow team focus.** A block that lists everyone's things (New files) shows items for everyone plus items in the viewer's projects, and leaves out items that belong only to other teams. It asks through a hook that Drop Teams implements (`hook_drop_files_hidden_projects()` returns the projects to leave out), so without Drop Teams it lists everything. An item that is also in one of the viewer's projects stays. This is focus, not privacy: the full list stays one click away and unfiltered, and the block links to it.
- **Lists of things that aren't work** (files, links) don't use `drop_suite_work_list()`, which is built around due dates and "Mark done". They use a compact list of their own: icon, title link, a muted meta line (kind or size, who added it and when), and the row's personal action (a pin) at the right. Drop Files: `drop_files_item_list()`, classes `drop-files-mini-list` and `drop-files-mini-item`.
- **Style blocks with the module's own CSS and the shared custom properties** (`--drop-border`, `--drop-text-muted`, `--drop-danger`), never with another module's class names, since the block can be placed without that module's page.

## Page Width

- **Side menu (default)**: content starts next to the rail and uses the full width; narrow pages keep their max-width but sit on the left. The per-person Page width preference is hidden, as it has nothing to change.
- **Default max-width (top bar)**: 1600px via `.l-wrapper-inner`.
- **Narrow pages**: Entity view pages (ticket, task, contact, goal, doc, settings)
  get the `drop-narrow-page` class, which applies a configurable max-width
  (set at `drop/settings/base`). This keeps reading-focused pages comfortable.
  Detected by `_drop_suite_is_narrow_page()`.
- **Kanban-wide mode**: The kanban board gets `layout-kanban-wide` class, expanding
  to `max-width: 95vw` so columns have room to spread.
- **Header region**: The `.l-header-inner` wrapper follows the Backdrop core layout
  convention and carries `container container-fluid` classes, matching moscone,
  boxton, and the other core layouts. This ensures the header sits inside the
  theme's standard container width rather than escaping it when the drop-nav
  block uses its full-bleed negative-margin trick. Don't remove these classes.

## Use of Color

All colours are CSS custom properties defined in the `:root` block of
`drop_suite.css`. That file is the single source of truth, so Drop Suite has
the same colours on every theme.

**Base palette** (defaults; also listed in `drop_suite_palette()`, keep the two
in sync):

| Property | Default | Used for |
|---|---|---|
| `--drop-primary` | #1565c0 | Links, primary buttons, active items |
| `--drop-primary-dark` | #0d47a1 | Hover state of primary |
| `--drop-text` | #222222 | Body text in Drop Suite components |
| `--drop-text-secondary` | #555555 | Secondary text, labels |
| `--drop-text-muted` | #888888 | Meta text, hints, empty states |
| `--drop-border` | #e0e0e0 | Borders and dividers |
| `--drop-bg-subtle` | #f5f5f5 | Subtle panels, striped rows |
| `--drop-bg-hover` | #f0f0f0 | Row and item hover |
| `--drop-highlight` | #e3f2fd | Selected or highlighted items |
| `--drop-success` | #2e7d32 | Completed, success states |
| `--drop-warning` | #b26a00 | Warnings and attention flags |
| `--drop-danger` | #c62828 | Errors, destructive actions |
| `--drop-accent-green` | #2e7d32 | Category accent: calendar |
| `--drop-accent-teal` | #00838f | Category accent: tickets |
| `--drop-accent-orange` | #e65100 | Category accent: milestones, CRM activities |
| `--drop-accent-purple` | #6a1b9a | Category accent: notifications |
| `--drop-nav-bg` | #263238 | Primary nav bar background (deliberately not the theme's menu colour, so Drop Suite reads as its own section) |
| `--drop-nav-text` | #ffffff | Primary nav bar text, icons and the active item's pill |

**Design Tokens.** When the Design Tokens module is enabled, the palette
appears as a "Drop Suite" group on the theme's Design Tokens page (added by
`drop_suite_design_tokens_info_alter()`). Saved values override the defaults.
Drop Suite colours are **not** mapped onto a theme's own tokens: Opera's
`--color-primary`, for example, is its header background, not an accent colour.

**Opera scheme.** On Opera, Drop Suite adds an "Opera with Drop Suite" scheme
to the scheme selector: Opera's default look, with Drop Suite's primary and
highlight colours in matching maroon (`#6e0e0a`, hover `#580b08`, highlight
`#f8f3f3`). This is the recommended setup. Opera's other schemes reset the
Drop Suite colours to the blue defaults, so switching schemes never leaves
mismatched colours behind. Meaning colours (priority, due dates, success,
warning, danger) are the same in every scheme.

**Hard-coded colours.** Never write a palette colour as a bare hex value
(`color: #1565c0`); always use the property (`color: var(--drop-primary,
#1565c0)`), or the page will not follow the scheme.

**Priority colors (5 levels):**
| Level    | Badge color | Row background |
|----------|-------------|----------------|
| Critical | #7b0000     | #fff5f5        |
| High     | #c62828     | —              |
| Normal   | #1565c0     | #e3f2fd        |
| Low      | #757575     | #f5f5f5        |
| None     | #bdbdbd     | #f9f9f9        |

Properties: `--drop-priority-{level}-color`, `-bg`, `-text` (and
`--drop-priority-critical-row-bg`).

**Due date status:** `--drop-overdue-color` / `-bg`, `--drop-due-soon-color` /
`-bg`, `--drop-due-today-color` / `-bg`.
- Overdue: red (#c62828), bg #fff5f5
- Due soon: orange (#e65100), bg #ffe082
- Due today: orange (#e65100), bg #fff8e1

**Category accents.** Each kind of work has one accent colour, used for its card title bar on the dashboard (`--drop-card-color`, set per block class) and for the same module's other pages when they want a touch of colour (the calendar page uses green for its day headers). Calendar: green, tickets: teal, milestones and activities: orange, notifications: purple, tasks: the primary colour. Colour marks *which* thing it is, never its state: state uses the meaning colours above (overdue red, success green). Keep colour to title bars, header tints and thin borders; body text stays dark on white. A new module takes an unused accent, or the primary colour, rather than adding one. The one exception to "no raw hex" is the small chips that tell iCal feeds apart on the calendar: they take a colour from a fixed list by the feed's label, because the feeds are the site's own data.

**Accent:**
- Teal left border on settings cards: `border-left: 3px solid #0891b2`

**Rules:**
- Use the custom properties, not raw hex values. Write them with the default
  as a fallback, e.g. `var(--drop-primary, #1565c0)`, so a module's CSS still
  works if it loads without `drop_suite.css`. The fallback must match the
  default in the table above.
- Only use names that are defined in `drop_suite.css`. Need a new colour? Add
  it to the `:root` block, to `drop_suite_palette()` and to the table above, in
  the same change. Don't invent a new name in a module's CSS.

**Exception: third-party brand marks.** An icon that stands for another
company's product may use that product's own colours as fixed values, because
the colour is how people recognise it: Google Docs blue `#4285f4`, Sheets green
`#0f9d58`, Slides yellow `#f4b400`, Forms purple `#7248b9`, Drive grey
`#5f6368` (Drop Files' link icons, `.drop-files-link-icon--*`). Only for the
mark itself, never for text, buttons or backgrounds, and always with a text
label or `title` so the colour is not the only clue.

## Icons

Use the Phosphor icons that ship with Backdrop core, through `icon()`:

```php
icon('warning', array('attributes' => array('width' => '16', 'height' => '16')));
```

Don't add icon fonts, image icons or other icon sets. Icon-only elements need
a text alternative: a `title` on the wrapper for the hover hint, plus an
`element-invisible` span for screen readers.

**Status flags** (a small marker that something needs attention, such as
overlapping time entries): an inline icon next to the item it describes,
coloured with `--drop-warning` (or `--drop-danger` for errors), with a `title`
that says what is wrong, e.g. "Overlaps with 10:30–11:15".

**Links that leave the site** (a Google Doc, a Drive folder, any address
outside Drop Suite): open in a new tab with `target="_blank"` and
`rel="noopener noreferrer"`, and put a small `arrow-square-out` icon (14px,
muted) right after the title, with a `title` ("Opens outside this site, in a
new tab") and the same words in an `element-invisible` span. Don't mark links
to files on the site the same way. Drop Files: `drop_files_external_mark()`;
the ticket Documents card should use the same mark.

**Personal pins** (a person's own favourites, shown in a "My …" block): a
`push-pin` icon button, an outline when off and `push-pin-fill` in
`--drop-primary` when on, with `role="button"`, `aria-pressed` and a `title`
("Pin to my dashboard" / "Unpin from my dashboard"). It switches in place
without reloading, updating every button for the same item on the page, and
without JavaScript it is a plain link (with a token) that pins and comes back.
Pins are private to each person. A list filtered to the viewer's pins shows a
"Pinned by me ×" badge. Drop Files: `drop_files_pin_button()`,
`drop_files.pin.js`. Reuse this pattern for favourites elsewhere rather than
a star or a "Favourite" link. Not the same as pinning something to the top
for everyone (a bulletin's "Pin to the top" checkbox and its "Pinned" badge),
which is an editor's choice on the item itself.

## Help panels and "?" icons

Help is shown by the optional Drop Help sub-module (`modules/drop_help`). A module describes its help in `hook_drop_help_info()` (see `drop_help.api.php`) and never prints help markup itself, so help for a disabled module can't appear and a site without Drop Help shows nothing.

- **Page help panel.** An "About this page" panel under the page title, built on the shared `<details class="drop-details">` pattern. Two to four sentences about what the page is for and the one thing to do next. It is open the first time; clicking the heading collapses it to its heading line, which stays on the page (saved per person). There is no separate "Got it" button: the heading does that. "Don't show again" removes one panel for one person for good; "Show all help panels again" on their account edit page brings every panel back. Never block the page. Write for someone new, in plain words, and don't repeat what the page title already says.
- **Title "?".** Drop Help puts a "?" after the page title on every page that has a panel, showing the same text as a popover, so the help is still one click away after the panel is collapsed or hidden. Modules add nothing for this.
- **"?" icon.** A small round "?" next to one thing: a status, a field, a button. One or two sentences, opened on click (and with Enter or Space), closed with Escape or a click elsewhere. It is plain markup, not an SVG, so it survives inside form labels, which Backdrop filters. Use it where the label can't say enough, and not on every field: a help line under every field doubles the form's height (see *Help text and labels*).
- **Longer explanations** go in the guide (a book in Drop Docs) and are linked as "Read more in the guide". Keep panel and icon text short and put the detail there.
- **Colours** come from the palette variables (`--drop-primary`, `--drop-highlight`, `--drop-border`); help adds none of its own.

## Selects

Long or growing lists (projects, people, clients) use the Select2 module's
searchable dropdown, not the browser's native popup (which can close as soon
as the mouse button is released on some systems). Add it with the shared
helper, never with raw settings, so every list looks and behaves the same:

```php
'#select2' => drop_suite_select2('wide'),
```

**Two widths, handled separately.** The closed box follows the layout; the open
list is as wide as its longest item.

- **The box.** `'wide'` (default; at least 18em) for long lists such as
  projects, `'normal'` (12em) for medium lists, `'narrow'` (no minimum) for
  filter bars and other tight places, where the box takes the width the layout
  gives it. Don't force every box to the same width: a filter bar full of
  selects needs narrow boxes.
- **The list.** Always opens wide enough for its longest item (up to 36em,
  longer names are cut with an ellipsis), so names never wrap onto two lines
  and the list stays short. This applies to every size, including `'narrow'`.
- **Look.** Rows are striped like Drop Suite tables, text is slightly smaller
  than the page, group headings (e.g. client names) are bold, the highlighted
  row uses the primary colour and the current choice is bold. All of this lives
  in `drop_suite.css`; don't restyle Select2 per module.

**Other rules.**

- Select2 is optional: without it the property is ignored and the native select
  is used, so don't make a module depend on it for this. Mention it as
  recommended when installing Drop Suite.
- The site setting "use for all select elements" is off in Drop Suite dev
  sites, so only selects that ask for it are enhanced.
- Grouped options (`<optgroup>`, e.g. projects by client) and the empty option
  (`— Select project —`) work as before; the empty option is the placeholder
  and clears the field.
- Short fixed lists (type, priority, status) stay native selects.
- Selects built in JavaScript (kanban modals) are not enhanced yet.

## Project lists

Everywhere a person picks a project, the list is **flat and alphabetical,
project names only, active projects only**. Don't group by client and don't
build your own query: call `drop_suite_project_options()` (optionally with a
user id to limit it to that person's projects), so every form, filter and tool
in a site lists projects the same way.

- Use the `'wide'` Select2 size for these lists (see *Selects*).
- Project names should say what they are (e.g. "Beacon Website"), since the
  client is not shown in the list. Typing part of the name finds it.
- If you need a different set (for example inactive projects too), add an
  argument to `drop_suite_project_options()` rather than a new query.
- **The empty option says what blank means.** Where a project is required
  but not chosen yet, it is `— Select project —`. Where no project is a real
  choice meaning the whole organisation (Drop Files), it is `— Everyone —`,
  and lists show "Everyone" in muted text for those items.
- This may become a setting later (grouped by client, or client shown after
  the name). Until then there is one list.

## Buttons

Opera (and several other themes) style default and `primary` submit buttons
the same, so use classes for visual hierarchy:

- The page-completion submit: default styling, plus `'#button_type' =>
  'primary'` for semantics.
- Auxiliary actions (Add row, Recalculate, Reset): add the `button-secondary`
  class so they recede.
- Destructive actions: add the `button-danger` class.
- **Send a test to me.** A form that emails many people (a bulletin) offers a `button-secondary` "Send a test to me" next to Save. It emails the content as it is in the form, only to the person editing it, with "[Test]" in the subject and a note at the top, and saves and publishes nothing: the form comes back as it was, with a message saying where the test went. Show it only when the email would actually be sent (the feature's email setting is on and the person has an address). Example: `drop_dashboard_bulletin_test_email_submit()`.
- A button that is a link (`l()` with the classes `button button-primary`) is not styled by every theme: Seven styles only `input.button-primary` and `button.button-primary`, so the link shows grey text on a dark blue hover background and can't be read. Give such a link its own colours in your module CSS (white text on `var(--drop-primary)`, a darker hover). Drop Start does this for its wizard buttons (`drop_start.wizard.css`).

## Entity Edit Forms

Standards for all add/edit forms across the Drop Suite (tickets, tasks, contacts,
activities, projects, goals, time entries, docs).

### Page setup

1. **Narrow page width** — all entity add/edit pages are registered in
   `_drop_suite_is_narrow_page()` so they get the `drop-narrow-page` class.

2. **Breadcrumbs** — every entity form sets breadcrumbs. Pattern:
   - Add: `Home > Drop Suite > Section`
   - Edit: `Home > Drop Suite > Section > Entity title`

3. **Page title** — set via `backdrop_set_title()`. Add forms say
   "Add [type]"; edit forms say "Edit [type]".

4. **CSS attachment** — every form attaches its module CSS via
   `$form['#attached']['css'][]`. Never rely on CSS being loaded elsewhere.

### Layout

Two layout patterns depending on form complexity:

**Two-column layout** (for forms with many metadata fields — tickets, contacts):
```php
$form['layout'] = array(
  '#type' => 'container',
  '#attributes' => array('class' => array('drop-form-layout')),
);
$form['layout']['main'] = array(
  '#type' => 'container',
  '#attributes' => array('class' => array('drop-form-main')),
);
$form['layout']['sidebar'] = array(
  '#type' => 'container',
  '#attributes' => array('class' => array('drop-form-sidebar')),
);
```
- Main column: title, body/description, file attachments, tags, other large fields.
- Sidebar: type, status, priority, assignee, dates, and other compact metadata.
- Use `#type => 'container'` (not fieldsets, not `#prefix`/`#suffix` divs).
  Containers do not nest `$form_state['values']` — values stay at the top level.
- Shared CSS classes (`drop-form-layout`, `drop-form-main`, `drop-form-sidebar`)
  defined in `drop_suite.css` so all modules get the same flex layout and
  responsive breakpoint.

**Single-column layout** (for simple forms — goals, time entries):
- No layout containers needed. Fields render in weight order at full width.
- Make efficient use of space: put small fields next to each other horizontally
  where it makes sense. Lists of short items can be displayed horizontally.

### Field ordering

Use explicit `#weight` on every form element. Never rely on declaration order.

| Range    | Purpose                                          |
|----------|--------------------------------------------------|
| -20..-10 | Primary fields (title, body, type, project)      |
| -9..0    | Secondary fields (status, priority, assignee)    |
| 1..40    | Optional / conditional fields (tags, files, etc) |
| 41..60   | Reserved for form_alter additions                |
| 50       | Active/status checkbox (near bottom)             |
| 51       | Confirmation checkboxes (duplicate warnings)     |
| 99       | Actions / submit button (always last)            |

### Entity storage on the form

Store the entity being edited on the `$form` array with a `#` key named
after the entity type:
```php
$form['#ticket'] = $ticket;
$form['#project'] = $project;
$form['#goal'] = $goal;
```
Not in `$form_state` — the form array is the standard Backdrop pattern.

### Field API integration

Call `field_attach_form()` to allow Field UI fields to appear on the form.
If fields need to be repositioned into a layout column, use an `#after_build`
callback:
```php
$form['#after_build'][] = '_mymodule_form_move_fields';
```

### Actions and buttons

```php
$form['actions'] = array('#type' => 'actions', '#weight' => 99);
$form['actions']['submit'] = array(
  '#type'  => 'submit',
  '#value' => $is_edit ? t('Save') : t('Add @type', array('@type' => $type_label)),
);
// Back to where the person started (?destination=), else $cancel_path.
$form['actions']['cancel'] = drop_suite_cancel_link($cancel_path);
```

Rules:
- **Always** use `'#weight' => 99` on the actions element.
- **Always** include a Cancel link, built with `drop_suite_cancel_link()`: it goes back to where the person started, the same place a save would (see "Where people land after an action" below). The default is the item's page when editing and the list when adding.
- **Button text**: sentence case — "Add ticket", "Save", "Add contact".
  Not title case ("Add Ticket").

### Where people land after an action

After adding, editing, closing, flagging or deleting something, people go back to the page they started from, with its filters, sort and page. Decided by Tim, 2026-12-21 (tid 970; audit in `notes/return-after-action-audit.md` in the dev project).

- **Edit, close, flag, reassign:** back to where they started. Editing from an item's own page returns to that page.
- **Add:** back to where they started, with a confirmation message that links to the new item ("Ticket [title] saved."). A child added from its parent returns to the parent. **Exceptions**, where the next step is on the new item: contacts (add email and phone), docs (keep writing), projects (Drop Teams' Members step). Their Add menu entries set `'return' => FALSE`.
- **Delete:** the list the person came from, with its filters, when known; otherwise the module's default list. Never the front page, and never the deleted item's page.
- **Cancel** goes where a save would.
- **Actions that update in place** (AJAX toggles, inline edits, the add dialog) already meet the rule.

How:
- Backdrop sends every form redirect and `backdrop_goto()` to `?destination=` when there is one, so a link that starts an action carries it: `l(t('Edit'), $path, drop_suite_return_link_options())`. It adds `backdrop_get_destination()` (current path and query), passes on an existing destination, and adds nothing on an add, edit or delete page.
- The Add menu adds it to every entry, except dialog entries (they return by themselves) and entries with `'return' => FALSE`.
- Submit handlers keep a sensible default redirect for when no destination came along (the item's page after an edit, the list after a delete). Don't unset `$_GET['destination']`.
- Use `drop_suite_return_path($default)` when code needs the target itself.
- **Don't** give a destination to a Delete link on the item's own page (it would come back to a page that no longer exists), or to the steps of a multi-step flow (CSV import, Drop Start wizard, payments, ticket merge).
- **Don't** build a path with `?` in it as a string (`'drop/time?date=…'`): `url()` encodes the `?`. Pass `array('query' => ...)`.

### Grouping and arranging fields

- **Name parts share one row** (prefix, first, middle, last, suffix), using a `drop-form-row` container. Other short, related fields go on one row too (birth date and gender, start and end date).
- **Short option lists run horizontally.** Checkbox and radio lists of short labels (contact type, rating) get the `drop-inline-options` class on the field wrapper. Long labels or more than about ten options stay vertical.
- **Put rarely used fields in a collapsed fieldset** (for example "Communication preferences"). Forms use `#type => 'fieldset'` with `#collapsible` and `#collapsed`, not `<details>` (see Collapsible Details).
- **Membership term starts are a date only.** Drop Membership Entity sets Membership Entity's "Term start date entry" to "Date only" (install and update hook only where no choice is saved; the settings form preselects it otherwise). Don't hide or replace Membership Entity's term fields with form alters: change its settings, or improve it upstream.
- **Main column holds what identifies the thing** (name, title, organization, type, rating, status note). The sidebar holds compact metadata (tags, groups, source, dates). Option lists that need width go in the main column, because the sidebar is only about 220px wide.
- **Move fields into the layout in the form builder**, right after `field_attach_form()`, not in `#after_build`. Moving before `form_builder()` runs keeps the array parents correct for AJAX widgets (Inline Entity Form, "Add another item"). Fields you don't place stay below the layout at full width, so site-specific Field UI fields still appear.
- **Never move an Inline Entity Form field into the layout while the form is built.** Inline Entity Form looks for its widget at the top level of the form when the parent is saved, and silently skips it (saving no new items and clearing the existing ones) if it is nested. Leave the field at the top level and move it into the layout in a `#pre_render` callback, which runs after submit. Test a save, not only the rendered form, after moving any field.
- **A note is a single line or a two-row textarea**, not a full-size editor. Set `#rows` on short notes.

### Forms inside forms

A form embedded in another (an Inline Entity Form) must not repeat the whole child form. Offer only the fields needed to create the thing (a name and a type) and let people finish it on its own page. Collapse it until someone asks to add one. Two sets of buttons on one page ("Create organization" / "Cancel" above "Save contact" / "Cancel") confuse people, so label the inner ones distinctly ("Add organization", "Discard").

### Help text and labels

- **Labels use sentence case** ("First name", "Job title"), matching button text.
- **Add help text only when the label isn't enough.** A help line under every field doubles the form's height. Put legal or policy explanations in one line at the top of their fieldset, not under each checkbox.
- **Don't reuse a label for different things on one form.** A "Status" note and an "Active" checkbox on the same form leave people guessing which is which.

### Current status

_Last checked April 2026. The Person, Organization and Household rows (one shared form, `crm_contact_form()`) were rechecked on 2026-11-28, and the Project row on 2026-12-19 (field rows, monitoring fieldset, trimmed help text); the other rows have not been and may be out of date. Check the code before relying on them._

| Form            | Module       | Breadcrumbs | Layout     | Actions #weight | Cancel | CSS attached |
|-----------------|--------------|-------------|------------|-----------------|--------|--------------|
| Ticket          | drop_tickets  | Yes         | Two-column | Needs fix       | Yes    | Yes          |
| Task            | drop_tasks    | No          | Single     | Needs fix       | Yes    | No           |
| Goal            | dropgoals    | No          | Single     | Needs fix       | Yes    | Yes          |
| Time Entry      | drop_time     | No          | Single     | Needs fix       | Yes    | No           |
| Person          | drop_crm      | Yes         | Two-column | Yes (99)        | Yes    | Yes          |
| Organization    | drop_crm      | Yes         | Two-column | Yes (99)        | Yes    | Yes          |
| Household       | drop_crm      | Yes         | Two-column | Yes (99)        | Yes    | Yes          |
| Activity        | drop_crm      | No          | Single     | Needs fix       | No     | No           |
| Project         | drop_suite    | Yes         | Single     | Yes (99)        | Yes    | Yes          |

## Settings Pages

### Path convention

Two patterns, chosen by *scope of ownership*:

- **Module-owned settings** live in the module's own URL namespace:
  `drop/<module>/settings` for the primary form, and
  `drop/<module>/settings/<subpage>` for sub-settings
  (e.g. `drop/tickets/settings/statuses`). Use this for any setting
  that's only meaningful when the module is enabled — Drop CRM contact
  types, Drop Tickets statuses, Drop Bridge integration credentials.
  Keeps the module self-contained so uninstalling it doesn't leave
  orphan routes under `drop/settings/`.

- **Cross-cutting settings** live in the centralized namespace:
  `drop/settings/<thing>`. Use this only for things that affect
  multiple modules or the Drop Suite platform as a whole — module
  enable/disable (`drop/settings/modules`), shared page widths
  (`drop/settings/base`), primary nav customization
  (`drop/settings/navigation`).

**Drop Suite is a special case.** Because drop_suite provides platform-wide
surfaces (page widths, primary nav), its settings use the centralized
path shape: `drop/settings/base`, `drop/settings/navigation` — not
`drop/base/settings/*`. (The home-nav tool historically lived at
`drop/settings/home-nav`; it has since moved into the Drop Start setup
wizard at `drop/start/step/home_nav`. The old path still 301-redirects
for existing bookmarks.)

**Tools are not settings.** Generators, maintenance utilities, and
one-shot actions live outside `/settings/` entirely. Drop Start at
`drop/start` is a tool, not a settings surface, and should not be
retrofitted into the settings namespace.

**Dashboard cards link to top-level settings pages**, not deep sub-pages.
A card for Drop Tickets points to `drop/tickets/settings`; sub-pages like
status management are reached via in-page links or tabs from the
top-level page. Don't add a dashboard card for every sub-setting.

**Prompt cards.** A card may carry a `dismiss_path` (a token-protected
callback) when it is a prompt rather than a permanent settings entry. The
"New to Drop Suite? Enable Drop Start" card is one: it uses the highlighted
`drop-settings-card--wizard` class, shows only while Drop Start is available
but not enabled, and disappears once it is enabled or dismissed.

### Layout rules

1. **Every section is a collapsible fieldset, collapsed by default** —
   `#collapsible => TRUE` and `#collapsed => TRUE`, no exceptions. All
   fieldsets closed on load gives the user a full inventory of settings
   at a glance and keeps submodule-added sections on equal visual footing
   with the parent module's own sections. No bare headings, no raw markup
   sections outside a fieldset.

2. **Navigation links go elsewhere** — the settings page is for *settings*.
   Links to Field UI, status management pages, etc. belong in the settings
   dashboard (`drop/settings`) or in contextual links, not as fieldsets on
   the settings form.

3. **Submit button is always last** — use `'#weight' => 99` on the actions
   element so form_alter additions (from submodules) can slot in before it
   without needing to know the exact weight math.

4. **Simple forms still use fieldsets** — even a single checkbox should be
   inside a collapsible fieldset. This keeps the page visually consistent
   and scannable when more settings are added later.

### Personal settings

A person's own settings (*My settings*) are the exception to "collapsed by default". People come to change one thing they may not know the name of, so every section is open. The form has the class `drop-settings-list` (`drop_suite.css`): section name on the left, fields on the right, a thin line between sections, and no boxes, coloured bars, capitals or tabs. Keep each section to a few fields, put short related fields side by side in a `drop-form-row` container, and write help text only where the label isn't enough. The Save bar stays at the bottom of the window while the form scrolls, so nobody has to look for it. Use the class only for personal settings, not for Site Architect settings pages.

### Fieldset template

```php
$form['section_name'] = array(
  '#type'        => 'fieldset',
  '#title'       => t('Section title'),
  '#description' => t('One sentence explaining what this group controls.'),
  '#collapsible' => TRUE,
  '#collapsed'   => TRUE,
  '#weight'      => 10,
);
$form['section_name']['my_setting'] = array(
  '#type'          => 'checkbox',
  '#title'         => t('Enable feature'),
  '#default_value' => $config->get('my_setting'),
);
```

### Weight conventions

| Range    | Purpose                                       |
|----------|-----------------------------------------------|
| -20..-10 | Core feature toggles (Features, Households)   |
| -5..0    | Primary settings (Outreach Goal, Activity Types) |
| 1..40    | Secondary / advanced settings                 |
| 41..60   | Reserved for form_alter additions (submodules) |
| 99       | Actions / submit button (always last)         |

### Submit button

```php
$form['actions'] = array('#type' => 'actions', '#weight' => 99);
$form['actions']['submit'] = array(
  '#type'  => 'submit',
  '#value' => t('Save settings'),
);
```

### Adding settings from a submodule

Use `hook_form_FORM_ID_alter()`. Pick a weight in the 41-60 range so the
section appears after the parent module's own settings but before the
submit button.

```php
function mysubmodule_form_parentmodule_settings_form_alter(&$form, &$form_state) {
  $form['my_section'] = array(
    '#type'        => 'fieldset',
    '#title'       => t('My Section'),
    '#collapsible' => TRUE,
    '#collapsed'   => TRUE,
    '#weight'      => 50,
  );
  // ...
  $form['#submit'][] = 'mysubmodule_settings_submit';
}
```

### Current status

_Last checked April 2026; it has not been updated since and may be out of date. Check the code before relying on it._

| Module       | Path                      | Follows guide? | Notes                          |
|--------------|---------------------------|----------------|--------------------------------|
| drop_suite    | drop/settings/base        | Yes            |                                |
| drop_crm      | drop/crm/settings         | Yes            |                                |
| drop_bridge   | drop/settings/bridge      | No             | Module-owned; should be drop/bridge/settings |
| drop_bridge   | drop/settings/inbound     | No             | Module-owned; should be drop/bridge/settings/inbound |
| drop_email    | drop/email/settings       | Yes            |                                |
| drop_monitor  | drop/monitor/settings     | Yes            |                                |
| drop_tickets  | drop/tickets/settings     | Mostly         | Status link is raw markup      |
| drop_docs     | drop/docs/settings        | Yes            |                                |

## Collapsible Details

Use native `<details>`/`<summary>` elements for content that should be
scannable but not always visible. Shared CSS classes live in `drop_suite.css`.

### Standard pattern

```html
<details class="drop-details">
  <summary class="drop-details-summary">Section title — brief status text</summary>
  <div class="drop-details-body">
    ...content...
  </div>
</details>
```

### Behavior

- **Collapsed by default** unless there is an actionable issue (error, outage,
  security update) — in that case add the `open` attribute.
- **Summary line** should include enough context that the person can decide
  whether to expand. Include a status indicator or count when available.
- **No JavaScript required** — `<details>` is natively interactive in all
  modern browsers.

### CSS classes

| Class                    | Purpose                                          |
|--------------------------|--------------------------------------------------|
| `.drop-details`          | Container — light background, border, radius     |
| `.drop-details-summary`  | Clickable header — uppercase label, arrow marker |
| `.drop-details-body`     | Inner content — padding, line-height             |
| `.drop-details-meta`     | Footer line — small, muted, links/timestamps     |

### When to use

- **Entity view pages** — collapsible info cards (site health, uptime, related
  data from other modules).
- **Dashboard cards** — expandable site lists, detail sections.
- **Admin pages** — optional detail that would clutter the page if always open.

### When NOT to use

- **Forms** — use `#type => 'fieldset'` with `#collapsible => TRUE` instead.
  Backdrop's FAPI handles form state persistence.
- **Primary content** — if the person always needs to see it, don't collapse it.

### Current usage

| Location                         | Class                        | Notes                        |
|----------------------------------|------------------------------|------------------------------|
| Project view: site health        | `drop-details`               | Opens if security update     |
| Project view: uptime             | `drop-details`               | Opens if site is down        |
| Monitor dashboard: site list     | `drop-monitor-sites-details`  | Module-specific (pre-pattern)|

## Related lists on entity pages

An entity's view page shows what belongs to it (a person's contact details, affiliations, relationships and activities; a project's members and tickets) as a stack of collapsible sections. Every such list uses the same section, so people learn it once.

```php
$output['members'] = array(
  '#weight' => $weight,
  '#prefix' => drop_suite_section_prefix(t('Members'), $add_link, TRUE, $count),
  '#suffix' => drop_suite_section_suffix(),
  'table'   => array('#theme' => 'table', '#header' => ..., '#rows' => ..., '#empty' => ...),
);
```

- **Title and count.** A short plural noun in sentence case, with the number of items in the title when the list can be counted ("Tickets (4)", passed as `$count`).
- **Add button on the right.** One "Add thing" link (class `drop-section-add`) in the header, or several inside a `drop-section-add-group` span. The class makes it a small outline button, the compact form of the section nav's secondary button, so an Add looks like a button everywhere in Drop Suite. It works on a `<button>` too, for an Add that opens a form on the page (Documents on a ticket). An Add whose form is a modal path opens in the modal: pass the link options through `drop_suite_modal_link_options()` ("Add child ticket" on a ticket page). Never solid: the solid button is the page's one main action, and several solid buttons stacked down a page compete. Label it like a Local Action, "Add <thing>" in sentence case, no "+" and no "New". The one exception is a group of buttons for kinds of the same thing, where the label is only the kind: "+ Email", "+ Phone", "+ Address" (the "+" stands for "Add"). Lists that are managed on a page of their own (members) use "Manage members" there, and "Add members" while the list is empty.
- **Why not a Local Action?** An entity page often has several lists that can each take a new item (members and tickets on a project), so the Add belongs to its list, not to the top of the page. Leave the section nav without an "Add …" button on these pages unless the page has one main thing to add.
- **A compact table inside**, with an `#empty` message that says what to do. Don't invent a different layout (comma-separated names, bare headings) for a list.
- **Open or collapsed.** Open when the list is what people come to the page for (tickets, members, activities). Collapsed for secondary lists (relationships, memberships). The summary line carries the title and count so people can decide without opening it.
- **Hover.** Only the title is underlined, to show that the row opens and closes. The arrow and the Add links are not, and the title isn't either while the pointer is on an Add link.
- **Order.** Set `#weight` from the Manage Display settings (`field_extra_fields_get_display()`), as for any other section on the page.
- **Help text** goes in one line at the top of the body (`<p class="crm-section-help">`), only when the table isn't self-explanatory.
- **Code.** `drop_suite_section_prefix()` and `drop_suite_section_suffix()` in `drop_suite.module`; CSS classes `drop-section-accordion`, `-summary`, `-title`, `-count`, `-body`, `-add-group` in `drop_suite.css`. `drop_crm_accordion_prefix()` and `_suffix()` still work but are deprecated: new code calls the Drop Suite functions.
- **Not for** key/value facts about the entity itself (prefix, contact, website): those stay `drop-meta-row` lines at the top of the page.

### Current status

| Page                        | List                          | Uses the section |
|-----------------------------|-------------------------------|------------------|
| Project                     | Members, Tickets              | Yes              |
| Person, Organization, Household | Contact details, affiliations, relationships, activities, memberships | Yes (through the deprecated Drop CRM wrappers) |
| Contact (Drop Tickets, Drop Time, Drop Bridge, Drop Newsletter) | Open tickets, projects, bridge links, subscriptions | Yes (through the deprecated Drop CRM wrappers) |

## Importing from a file (CSV)

The pattern first built for Drop CRM contacts (`drop/crm/import`, `drop_crm.import.inc`). Use it for any "bring in a spreadsheet" feature.

- **One page, three steps:** upload, match columns, preview. Use a multi-step form (`$form_state['storage']['step']` and `rebuild`); a "Start over" or "Back" button uses `#limit_validation_errors => array()`. Leave the page at default width, not narrow.
- **Upload:** `managed_file` (CSV, 5 MB), copy to a clean UTF-8 file in `temporary://` (strip the byte-order mark, convert Windows-1252, detect comma/semicolon/tab/pipe) and delete the upload. Refuse over the row limit with a message that says what to do.
- **Matching columns:** one dense table row per column (column name, a few examples, a select of targets grouped with optgroups, "Don't import" first). Guess from the column names so most files need no changes. A target that takes one value may be matched once; show a plain message when it is matched twice.
- **Preview before saving:** counts first (will import, skipped, can't import), then the first rows as they will be saved, then the rows that will not be imported with the reason. Nothing is saved until the Import button.
- **Import in batches** (Batch API, a small slice per operation) and record every import and every row's result in tables, so the results page can list problems and Undo knows what to remove.
- **Results page:** counts, the rows to look at, a CSV download of the rows not imported (original columns plus a reason, so the file can be fixed and imported again), and **Undo this import** (confirm form, batched, never touches records that were there before).
- Entities made on the side (an organization for a Company column, a new tag) are recorded and counted separately; Undo removes the organizations it made when nothing else uses them, and keeps tags and groups.
- Select-list fields (name prefix, suffix, gender) are matched to the field's current choices by key or label, ignoring case and punctuation. Values not on the list are reported in the preview with a checkbox (on by default) to add them; left off, the row imports without that value and says so.
- Yes/no columns (do not call, email opt-in) only ever switch a flag on; "email opt-in: no" means do not email. Dates are read with a "month first or day first" choice, guessed from the file (a part above 12 settles it). A cell that is not understood is left out with a note, never guessed. Notes become a completed `note` activity on the contact, and Undo removes them with the contacts.
- Warn in the preview when rows have data in unnamed columns or more cells than column names: it usually means an unquoted comma shifted the columns after it.
- Create taxonomy terms with `entity_create('taxonomy_term', ...)`, not `new TaxonomyTerm(...)`: only `entity_create()` gives the term a parent, and a term without one is missing from `taxonomy_get_tree()`.

## Entity View & Display Pattern

Custom entities in Drop Suite should behave like standard Backdrop entities:
fieldable, with Manage Display support, and listing pages as editable Views.

### Requirements

1. **Fieldable** — set `'fieldable' => TRUE` in `hook_entity_info()` with
   proper bundle admin paths for Field UI.
2. **Manage Display** — register pseudo-fields via `hook_field_extra_fields()`
   so module-rendered sections appear in the Manage Display form alongside
   Field API fields. Each section needs `label`, `description`, and `weight`.
3. **Respect display settings** — in the entity view callback, read display
   settings with `field_extra_fields_get_display()` and set `#weight` and
   `#access` on each render array element. Hidden fields get `#access = FALSE`.
4. **Views integration** — expose all schema columns via
   `hook_entity_property_info()` with correct types and getter callbacks.
   Entity Plus auto-generates Views handlers from these properties.
5. **Listing pages as Views** — ship a default view in
   `config/views.view.VIEWNAME.json`. Import in both `hook_install()` and an
   update hook. Remove hardcoded menu items for those paths so Views owns them.

### Implementation checklist

```
hook_entity_info()          → fieldable: TRUE, bundle admin paths
hook_field_extra_fields()   → register display pseudo-fields per bundle
hook_entity_property_info()  → expose all columns to Views
entity view callback        → field_extra_fields_get_display() for #weight/#access
config/views.view.*.json    → default listing view(s)
hook_install()              → import the view config
hook_update_NNNN()          → import the view config for existing sites
```

### Current status

_Last checked April 2026; it has not been updated since and may be out of date. Check the code before relying on it._

| Entity          | Module      | Fieldable | Extra fields | Properties | Views listing |
|-----------------|-------------|-----------|--------------|------------|---------------|
| Project         | drop_suite   | Yes       | Yes          | Yes        | Yes           |
| Person          | drop_crm     | Yes       | Yes          | Yes        | Yes           |
| Organization    | drop_crm     | Yes       | Yes          | Yes        | Yes           |
| Household       | drop_crm     | Yes       | Yes          | Yes        | Yes           |
| Activity        | drop_crm     | Yes       | No           | Yes        | No            |
| Contact Method  | drop_crm     | Yes       | No           | Yes        | No            |
| Ticket          | drop_tickets | Yes       | No           | Partial    | No            |
| Task            | drop_tasks   | Yes       | No           | Partial    | No            |
| Time Entry      | drop_time    | Yes       | No           | Partial    | No            |

## Ticket activity timeline

Show closed and reopened ticket events as full-width, labeled dividers in the
comment timeline. Keep the actor or automation message and timestamp visible
in the divider. The activity toggle hides dividers along with other events.
Use secondary text for the first-opened date and reopen count above the ticket
content.

Put **Merge into another ticket** with the source ticket's actions. Show a
confirmation with both ticket titles and the comment count before moving
content. The retained ticket displays a link to the destination above its
description.

## Status Messages

**Any status message that references a piece of content must link to that
content.** The message is usually the admin's only confirmation that an
action succeeded — a plain name in italics is a dead end. The link lets
them jump straight to what they just touched.

```php
// Wrong:
backdrop_set_message(t('Project %name saved.', array(
  '%name' => $project->name,
)));

// Right:
backdrop_set_message(t('Project !link saved.', array(
  '!link' => l($project->name, 'drop/projects/' . $project->pid),
)));
```

Use the `!placeholder` form (not `%` or `@`) when the replacement value
is already-safe HTML from `l()`. `l()` handles URL and label escaping
internally; the `!` prefix tells `t()` to trust it.

**Exceptions — do NOT force a link when:**

- The entity has been **deleted** by the action ("File deleted" —
  nothing to link to). Use plain `%name` or omit the name entirely.
- The message references a **setting or configuration value** rather
  than an entity ("Navigation saved", "Statuses saved", "Settings saved").
- The message is **generic** about a batch operation ("@count items
  deleted") where no single item is meaningful.

For create/update/link operations — always link.
