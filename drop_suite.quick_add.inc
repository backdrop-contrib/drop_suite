<?php
/**
 * @file
 * The Add menu in the Drop nav bar ("Quick add").
 *
 * A short list of "create something" links, available from every Drop Suite
 * page. Modules offer entries through hook_drop_quick_add_links(); Site
 * Architects rename, reorder, hide and add their own at
 * drop/settings/quick-add (config drop_suite.quick_add, the same shape as
 * drop_suite.navigation).
 */

/**
 * Collects all hook_drop_quick_add_links() entries, keyed by path.
 *
 * Results are raw (no access check, no overrides applied), so the settings
 * page can show every entry whatever the viewer's roles. Each entry is an
 * array with:
 * - title: (string) The label, a noun ("Task"): the menu button says "Add".
 * - path: (string) Internal path of the page that creates the thing.
 * - query: (array, optional) Query string parameters for the link.
 * - icon: (string, optional) Phosphor icon name.
 * - permission: (string, optional) Permission needed to see the entry. The
 *   target page's own access check always applies as well.
 * - weight: (int, optional) Sort order.
 * - visible: (bool, optional) FALSE to hide the entry at runtime.
 * - return: (bool, optional) FALSE when people should land on the new item
 *   after adding it instead of returning to the page they started from (see
 *   drop_suite_return_link_options()). Defaults to TRUE.
 *
 * The 'module' key is added so the settings page can show where an entry
 * comes from.
 *
 * @return array
 *   Entries keyed by path.
 */
function _drop_suite_hook_quick_add_items() {
  $items = &backdrop_static(__FUNCTION__);
  if (isset($items)) {
    return $items;
  }
  $items = array();
  foreach (module_implements('drop_quick_add_links') as $module) {
    $links = module_invoke($module, 'drop_quick_add_links');
    if (!is_array($links)) {
      continue;
    }
    foreach ($links as $link) {
      if (empty($link['path']) || empty($link['title'])) {
        continue;
      }
      if (!isset($items[$link['path']])) {
        $link['module'] = $module;
        if (!isset($link['weight'])) {
          $link['weight'] = 0;
        }
        $items[$link['path']] = $link;
      }
    }
  }
  return $items;
}

/**
 * Returns the Add menu entries the current person may use, sorted by weight.
 *
 * Combines the module entries with the drop_suite.quick_add overrides and the
 * Site Architect's own entries, then drops hidden entries and those the
 * person has no access to.
 *
 * @return array
 *   Entries (see _drop_suite_hook_quick_add_items()); empty if there are none.
 */
function _drop_suite_quick_add_links() {
  $config = config('drop_suite.quick_add');
  $overrides = $config->get('overrides');
  $shortcuts = $config->get('shortcuts');
  if (!is_array($overrides)) {
    $overrides = array();
  }
  if (!is_array($shortcuts)) {
    $shortcuts = array();
  }

  $links = array();
  foreach (_drop_suite_hook_quick_add_items() as $path => $link) {
    if (isset($overrides[$path])) {
      $override = $overrides[$path];
      if (!empty($override['hidden'])) {
        continue;
      }
      foreach (array('title', 'icon') as $key) {
        if (isset($override[$key]) && $override[$key] !== '') {
          $link[$key] = $override[$key];
        }
      }
      if (isset($override['weight'])) {
        $link['weight'] = (int) $override['weight'];
      }
    }
    $links[] = $link;
  }

  // Site Architect entries have no module-declared permission; the target
  // page's access check below keeps them from showing to the wrong people.
  foreach ($shortcuts as $shortcut) {
    if (!is_array($shortcut) || empty($shortcut['path']) || !empty($shortcut['hidden'])) {
      continue;
    }
    $parsed = _drop_suite_quick_add_split_path($shortcut['path']);
    $links[] = array(
      'title'  => isset($shortcut['title']) && $shortcut['title'] !== '' ? $shortcut['title'] : $shortcut['path'],
      'path'   => $parsed['path'],
      'query'  => $parsed['query'],
      'icon'   => isset($shortcut['icon']) ? $shortcut['icon'] : NULL,
      'weight' => isset($shortcut['weight']) ? (int) $shortcut['weight'] : 50,
    );
  }

  $links = array_filter($links, function($link) {
    if (isset($link['visible']) && !$link['visible']) {
      return FALSE;
    }
    if (!empty($link['permission']) && !user_access($link['permission'])) {
      return FALSE;
    }
    // The target page decides: the same automatic check the primary nav uses.
    // External URLs and unknown paths fall through and stay visible.
    $router = menu_get_item($link['path']);
    if (is_array($router) && isset($router['access']) && !$router['access']) {
      return FALSE;
    }
    return TRUE;
  });
  if (empty($links)) {
    return array();
  }
  backdrop_sort($links, array('weight' => SORT_NUMERIC, 'title' => SORT_STRING));
  return $links;
}

/**
 * Splits a path that may carry a query string, as a person might type it.
 *
 * @param string $path
 *   For example "admin/people/create?destination=drop/directory".
 *
 * @return array
 *   An array with 'path' (string) and 'query' (array).
 */
function _drop_suite_quick_add_split_path($path) {
  $parsed = backdrop_parse_url(trim($path));
  return array(
    'path'  => $parsed['path'],
    'query' => isset($parsed['query']) ? $parsed['query'] : array(),
  );
}

/**
 * Builds the Add menu HTML for the Drop nav bar.
 *
 * @return string
 *   A details element with the entries, or an empty string if the person may
 *   not add anything.
 */
function _drop_suite_render_quick_add() {
  $links = _drop_suite_quick_add_links();
  if (empty($links)) {
    return '';
  }
  $show_icons = config_get('drop_suite.navigation', 'show_icons');
  if ($show_icons === NULL) {
    $show_icons = TRUE;
  }

  $items = '';
  foreach ($links as $link) {
    $icon_html = '';
    if ($show_icons && !empty($link['icon']) && function_exists('icon')) {
      $rendered = icon(strtolower($link['icon']), array(
        'attributes' => array('width' => 16, 'height' => 16, 'class' => array('drop-nav-icon-svg')),
      ));
      if ($rendered) {
        $icon_html = '<span class="drop-nav-icon">' . $rendered . '</span>';
      }
    }
    $options = array('html' => TRUE);
    if (!empty($link['query'])) {
      $options['query'] = $link['query'];
    }
    // Dialog forms return to the page they were opened from by themselves;
    // other entries bring people back here after adding.
    if (!drop_suite_modal_link_options($link['path'], $options) && (!isset($link['return']) || $link['return'])) {
      $options = drop_suite_return_link_options($options);
    }
    $items .= '<li>' . l($icon_html . check_plain($link['title']), $link['path'], $options) . '</li>';
  }

  backdrop_add_js(backdrop_get_path('module', 'drop_suite') . '/drop_suite.quick_add.js');

  $plus = function_exists('icon')
    ? icon('plus', array('attributes' => array('width' => 14, 'height' => 14, 'aria-hidden' => 'true')))
    : '';
  return '<details class="drop-quickadd">'
    . '<summary>' . $plus . '<span>' . t('Add') . '</span></summary>'
    . '<ul class="drop-quickadd__list">' . $items . '</ul>'
    . '</details>';
}

// ---------------------------------------------------------------------------
// Settings page: drop/settings/quick-add
// ---------------------------------------------------------------------------

/**
 * Page callback: the Add menu settings form.
 */
function drop_suite_quick_add_page() {
  backdrop_set_title(t('Add menu'));
  return backdrop_get_form('drop_suite_quick_add_form');
}

/**
 * Form builder: rename, reorder, hide and add entries of the Add menu.
 */
function drop_suite_quick_add_form($form, &$form_state) {
  $form['#theme'] = 'drop_suite_quick_add_form';
  $form['#tree'] = TRUE;

  $config = config('drop_suite.quick_add');
  $overrides = $config->get('overrides');
  $shortcuts = $config->get('shortcuts');
  if (!is_array($overrides)) {
    $overrides = array();
  }
  if (!is_array($shortcuts)) {
    $shortcuts = array();
  }

  $rows = array();
  foreach (_drop_suite_hook_quick_add_items() as $path => $item) {
    $override = isset($overrides[$path]) ? $overrides[$path] : array();
    $default_icon = isset($item['icon']) ? $item['icon'] : '';
    $rows[] = array(
      'kind'          => 'module',
      'row_id'        => 'mod:' . $path,
      'path'          => $path,
      'title'         => isset($override['title']) && $override['title'] !== '' ? $override['title'] : $item['title'],
      'icon'          => isset($override['icon']) ? $override['icon'] : $default_icon,
      'weight'        => isset($override['weight']) ? (int) $override['weight'] : (int) $item['weight'],
      'hidden'        => !empty($override['hidden']),
      'source_module' => isset($item['module']) ? $item['module'] : '',
    );
  }
  foreach ($shortcuts as $index => $shortcut) {
    if (!is_array($shortcut) || empty($shortcut['path'])) {
      continue;
    }
    $rows[] = array(
      'kind'   => 'shortcut',
      'row_id' => 'sc:' . $index,
      'path'   => $shortcut['path'],
      'title'  => isset($shortcut['title']) ? $shortcut['title'] : $shortcut['path'],
      'icon'   => isset($shortcut['icon']) ? $shortcut['icon'] : '',
      'weight' => isset($shortcut['weight']) ? (int) $shortcut['weight'] : 50,
      'hidden' => !empty($shortcut['hidden']),
    );
  }
  usort($rows, function($a, $b) {
    if ($a['weight'] === $b['weight']) {
      return strcmp($a['title'], $b['title']);
    }
    return $a['weight'] - $b['weight'];
  });

  $form['intro'] = array(
    '#markup' =>
      '<ul>' .
        '<li>' . t('The Add menu in the Drop Suite navigation bar lists these entries. People only see the ones they are allowed to use.') . '</li>' .
        '<li>' . t('Reorder by dragging. Rename, hide, or give an entry a Phosphor icon.') . '</li>' .
        '<li>' . t('Module-supplied entries cannot be deleted. Hide them instead.') . '</li>' .
        '<li>' . t('Add your own below, for example <code>admin/structure/taxonomy/drop_boards/add</code> labelled "Board".') . '</li>' .
      '</ul>',
  );

  $form['items'] = array('#type' => 'container');
  foreach ($rows as $row) {
    $row_id = $row['row_id'];
    $form['items'][$row_id] = array('#type' => 'container');
    $form['items'][$row_id]['title'] = array(
      '#type' => 'textfield',
      '#default_value' => $row['title'],
      '#size' => 20,
      '#maxlength' => 128,
    );
    $form['items'][$row_id]['icon'] = array(
      '#type' => 'textfield',
      '#default_value' => $row['icon'],
      '#size' => 14,
      '#maxlength' => 64,
      '#attributes' => array('placeholder' => t('e.g. kanban')),
    );
    if ($row['kind'] === 'module') {
      $form['items'][$row_id]['path_display'] = array(
        '#markup' => '<code>' . check_plain($row['path']) . '</code>' .
          (!empty($row['source_module']) ? ' <small>(' . check_plain($row['source_module']) . ')</small>' : ''),
      );
    }
    else {
      $form['items'][$row_id]['path_edit'] = array(
        '#type' => 'textfield',
        '#default_value' => $row['path'],
        '#size' => 28,
        '#maxlength' => 255,
      );
    }
    $form['items'][$row_id]['hidden'] = array(
      '#type' => 'checkbox',
      '#default_value' => $row['hidden'],
    );
    $form['items'][$row_id]['weight'] = array(
      '#type' => 'number',
      '#default_value' => $row['weight'],
      '#size' => 4,
      '#attributes' => array('class' => array('drop-quickadd-weight')),
    );
    if ($row['kind'] === 'shortcut') {
      $form['items'][$row_id]['delete'] = array(
        '#type' => 'checkbox',
        '#default_value' => FALSE,
      );
    }
    else {
      $form['items'][$row_id]['delete'] = array(
        '#markup' => '<span class="drop-quickadd-nodelete" title="' . t('Module-supplied entry: hide it instead of deleting') . '">—</span>',
      );
    }
  }

  $form['new_shortcut'] = array(
    '#type' => 'fieldset',
    '#title' => t('Add an entry'),
    '#description' => t('Shown to everyone who may open the page. Add one entry per save.'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['new_shortcut']['title'] = array(
    '#type' => 'textfield',
    '#title' => t('Label'),
    '#size' => 20,
    '#maxlength' => 128,
  );
  $form['new_shortcut']['path'] = array(
    '#type' => 'textfield',
    '#title' => t('Path'),
    '#size' => 30,
    '#maxlength' => 255,
    '#description' => t('Internal path, optionally with a query string (for example <code>node/add/page</code>).'),
  );
  $form['new_shortcut']['icon'] = array(
    '#type' => 'textfield',
    '#title' => t('Icon'),
    '#size' => 14,
    '#maxlength' => 64,
    '#attributes' => array('placeholder' => t('e.g. kanban')),
  );
  $form['new_shortcut']['weight'] = array(
    '#type' => 'number',
    '#title' => t('Weight'),
    '#default_value' => 50,
    '#size' => 4,
  );

  $form['actions'] = array('#type' => 'actions');
  $form['actions']['submit'] = array(
    '#type'  => 'submit',
    '#value' => t('Save Add menu'),
  );
  $form['actions']['reset'] = array(
    '#type'   => 'submit',
    '#value'  => t('Reset to defaults'),
    '#submit' => array('drop_suite_quick_add_form_reset_submit'),
  );
  return $form;
}

/**
 * Form validation: a new entry needs both a label and a path.
 */
function drop_suite_quick_add_form_validate($form, &$form_state) {
  $new = isset($form_state['values']['new_shortcut']) ? $form_state['values']['new_shortcut'] : array();
  $has_title = !empty($new['title']);
  $has_path = !empty($new['path']) && trim($new['path']) !== '';
  if ($has_title && !$has_path) {
    form_set_error('new_shortcut][path', t('Enter the path the new entry should open.'));
  }
  if ($has_path && !$has_title) {
    form_set_error('new_shortcut][title', t('Enter a label for the new entry.'));
  }
}

/**
 * Theme function for the form: a draggable table.
 */
function theme_drop_suite_quick_add_form($variables) {
  $form = $variables['form'];

  backdrop_add_css('
    .drop-quickadd-admin-table td,
    .drop-quickadd-admin-table th { padding: 4px 8px; vertical-align: middle; }
    .drop-quickadd-admin-table input[type="text"],
    .drop-quickadd-admin-table input[type="number"] { margin: 0; padding: 4px 6px; }
    .drop-quickadd-admin-table .form-item { margin: 0; }
    .drop-quickadd-admin-table code { font-size: 0.85em; }
    .drop-quickadd-admin-table small { color: #666; font-size: 0.8em; }
    .drop-quickadd-nodelete { color: #aaa; }
  ', 'inline');

  $header = array(t('Label'), t('Icon'), t('Path'), t('Hide'), t('Weight'), t('Delete'));
  $rows = array();
  if (isset($form['items'])) {
    foreach (element_children($form['items']) as $row_id) {
      $path_cell = isset($form['items'][$row_id]['path_display'])
        ? backdrop_render($form['items'][$row_id]['path_display'])
        : backdrop_render($form['items'][$row_id]['path_edit']);
      $rows[] = array(
        'data' => array(
          backdrop_render($form['items'][$row_id]['title']),
          backdrop_render($form['items'][$row_id]['icon']),
          $path_cell,
          backdrop_render($form['items'][$row_id]['hidden']),
          backdrop_render($form['items'][$row_id]['weight']),
          backdrop_render($form['items'][$row_id]['delete']),
        ),
        'class' => array('draggable'),
      );
    }
  }

  $output = '';
  if (isset($form['intro'])) {
    $output .= backdrop_render($form['intro']);
  }
  $output .= theme('table', array(
    'header' => $header,
    'rows'   => $rows,
    'empty'  => t('No entries.'),
    'attributes' => array(
      'id'    => 'drop-quickadd-admin-table',
      'class' => array('drop-quickadd-admin-table'),
    ),
  ));
  backdrop_add_tabledrag('drop-quickadd-admin-table', 'order', 'sibling', 'drop-quickadd-weight');
  $output .= backdrop_render_children($form);
  return $output;
}

/**
 * Form submit: save the overrides and the Site Architect's own entries.
 */
function drop_suite_quick_add_form_submit($form, &$form_state) {
  $values = $form_state['values'];
  $hook_items = _drop_suite_hook_quick_add_items();
  $new_overrides = array();
  $new_shortcuts = array();

  if (!empty($values['items']) && is_array($values['items'])) {
    foreach ($values['items'] as $row_id => $fields) {
      if (strpos($row_id, 'mod:') === 0) {
        $path = substr($row_id, 4);
        $hook_item = isset($hook_items[$path]) ? $hook_items[$path] : array();
        $default_title  = isset($hook_item['title']) ? (string) $hook_item['title'] : '';
        $default_icon   = isset($hook_item['icon']) ? strtolower($hook_item['icon']) : '';
        $default_weight = isset($hook_item['weight']) ? (int) $hook_item['weight'] : 0;

        // Only what differs from the module's default is stored, so a module
        // can improve its defaults later without being overridden.
        $override = array();
        if (isset($fields['title']) && $fields['title'] !== '' && $fields['title'] !== $default_title) {
          $override['title'] = $fields['title'];
        }
        if (isset($fields['icon']) && $fields['icon'] !== '' && strtolower($fields['icon']) !== $default_icon) {
          $override['icon'] = strtolower($fields['icon']);
        }
        if (isset($fields['weight']) && (int) $fields['weight'] !== $default_weight) {
          $override['weight'] = (int) $fields['weight'];
        }
        if (!empty($fields['hidden'])) {
          $override['hidden'] = TRUE;
        }
        if (!empty($override)) {
          $new_overrides[$path] = $override;
        }
      }
      elseif (strpos($row_id, 'sc:') === 0) {
        if (!empty($fields['delete'])) {
          continue;
        }
        $path = isset($fields['path_edit']) ? trim($fields['path_edit']) : '';
        if ($path === '') {
          continue;
        }
        $new_shortcuts[] = array(
          'title'  => isset($fields['title']) ? $fields['title'] : $path,
          'path'   => $path,
          'icon'   => isset($fields['icon']) ? strtolower($fields['icon']) : '',
          'weight' => isset($fields['weight']) ? (int) $fields['weight'] : 50,
          'hidden' => !empty($fields['hidden']),
        );
      }
    }
  }

  if (!empty($values['new_shortcut']['path'])) {
    $new_shortcuts[] = array(
      'title'  => !empty($values['new_shortcut']['title']) ? $values['new_shortcut']['title'] : $values['new_shortcut']['path'],
      'path'   => trim($values['new_shortcut']['path']),
      'icon'   => !empty($values['new_shortcut']['icon']) ? strtolower($values['new_shortcut']['icon']) : '',
      'weight' => isset($values['new_shortcut']['weight']) ? (int) $values['new_shortcut']['weight'] : 50,
      'hidden' => FALSE,
    );
  }

  $config = config('drop_suite.quick_add');
  $config->set('overrides', $new_overrides);
  $config->set('shortcuts', $new_shortcuts);
  $config->save();

  backdrop_set_message(t('Add menu saved.'));
  $form_state['redirect'] = 'drop/settings/quick-add';
}

/**
 * Form submit: clear all overrides and custom entries.
 */
function drop_suite_quick_add_form_reset_submit($form, &$form_state) {
  $config = config('drop_suite.quick_add');
  $config->set('overrides', array());
  $config->set('shortcuts', array());
  $config->save();
  backdrop_set_message(t('Add menu reset to the defaults.'));
  $form_state['redirect'] = 'drop/settings/quick-add';
}
