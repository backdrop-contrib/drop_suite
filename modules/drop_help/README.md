# Drop Help

Optional help for Drop Suite, for people who are new to it. Nothing is forced: there is no tour and no required order. Help is there when you want it and stays out of the way when you don't.

## What it adds

- **"About this page" panels.** A short panel under the page title. It is open the first time you visit a page. Click its heading to collapse it; the heading stays on the page and your choice is saved per person. If the wording of a panel changes, it opens again. "Don't show again" removes a panel for you for good, even if its wording changes.
- **A "?" after the page title** on every page that has a panel. It shows the same text as a popover, so help stays one click away after the panel is collapsed or hidden; for a hidden panel it also offers "Show the panel on this page again".
- **"?" icons.** A small icon next to one thing (for example a field on a form). Click it, or press Enter or Space, for a short explanation.
- **A guide.** When Drop Docs is enabled, a "Drop Suite Guide" book is created with longer explanations, and panels and icons link to it. The pages are ordinary docs: edit them to fit your organisation. They are never overwritten or deleted by Drop Help.

Drop Docs is optional. Without it, panels and icons still work and the guide links are left out.

## Settings

`drop/help/settings` (permission: Administer Drop Help):

- Turn panels or "?" icons off for everyone.
- Create any guide pages that are missing (for example after enabling another module or deleting a page).

Each person can bring back panels they collapsed or hid with "Show all help panels again" on their account edit page. Hiding a panel shows a message pointing there.

## For module authors

Describe your help in `hook_drop_help_info()` and your guide pages in `hook_drop_help_guide_info()`. See `drop_help.api.php`. Drop CRM is the example (`drop_crm.help.inc`). Help for a disabled module never appears, and if Drop Help is not enabled your hooks are never called, so there is nothing to guard.

## Tests

```
php core/scripts/run-tests.sh --group "Drop Help"
```
