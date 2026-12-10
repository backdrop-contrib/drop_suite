<?php
/**
 * @file
 * Hooks provided by Drop Help.
 */

/**
 * Describes help that Drop Help can show.
 *
 * Any module can implement this hook. Help for a disabled module never
 * appears, because its hook is not called.
 *
 * Each item is keyed by a unique id (use "module.thing") and has:
 * - type: 'page' for a help panel at the top of a page, or 'item' for a "?"
 *   icon next to one thing.
 * - title: (page only) short heading for the panel.
 * - text: two to four sentences for a panel, one or two for an icon. Plain
 *   text; links, em, strong and code are allowed.
 * - paths: (page only) array of path patterns for backdrop_match_path(),
 *   for example array('drop/crm/people', 'drop/crm/people/*').
 * - form: (item only, optional) array with 'form_id' (string or array) and
 *   'element' (string or array of form element or field names). Drop Help adds
 *   the icon to the label of those elements. Without it, place the icon
 *   yourself with drop_help_icon().
 * - guide: (optional) id of a guide page declared in
 *   hook_drop_help_guide_info(). A "Read more in the guide" link is shown
 *   when that page exists and the person can view it.
 * - permission: (optional) the person needs this permission to see the item.
 * - weight: (optional) order when several panels match one page.
 *
 * @return array
 *   Help items keyed by id.
 */
function hook_drop_help_info() {
  $items['mymodule.contacts'] = array(
    'type' => 'page',
    'title' => t('Contacts'),
    'text' => t('Everyone you work with. Open a contact to see their history.'),
    'paths' => array('mymodule/contacts'),
    'guide' => 'mymodule-contacts',
  );
  $items['mymodule.contact_type'] = array(
    'type' => 'item',
    'text' => t('Person, organization or household.'),
    'form' => array(
      'form_id' => 'mymodule_contact_form',
      'element' => 'field_contact_type',
    ),
  );
  return $items;
}

/**
 * Alters help items collected from hook_drop_help_info().
 *
 * Lets a site or module change text, paths and guide links.
 *
 * @param array $items
 *   Help items keyed by id. Each has a 'module' key added by Drop Help.
 */
function hook_drop_help_info_alter(array &$items) {
  $items['mymodule.contacts']['text'] = t('Our own wording.');
}

/**
 * Declares guide pages for the Drop Suite Guide book in Drop Docs.
 *
 * Drop Help creates the book and any pages that are missing when Drop Docs is
 * enabled: on install, when a module is enabled, and from the settings page.
 * It never changes or deletes a page that already exists, so edits made on a
 * site are kept.
 *
 * Each page is keyed by a unique id and has:
 * - title: page title.
 * - body: path, relative to the declaring module, of an HTML file holding
 *   the page body, for example 'help/contacts.html'.
 * - parent: (optional) id of another guide page to nest under.
 * - weight: (optional) order among siblings.
 *
 * @return array
 *   Guide pages keyed by id.
 */
function hook_drop_help_guide_info() {
  $pages['mymodule'] = array(
    'title' => t('My module'),
    'body' => 'help/mymodule.html',
    'weight' => 10,
  );
  $pages['mymodule-contacts'] = array(
    'title' => t('Contacts'),
    'body' => 'help/contacts.html',
    'parent' => 'mymodule',
  );
  return $pages;
}
