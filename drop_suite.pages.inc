<?php
/**
 * @file
 * Page callbacks for drop_suite module.
 */

/**
 * Page callback for drop: sends the person to the first Drop Suite section
 * they can open (the first link of the Drop nav, other than "Website").
 *
 * Only used when Drop Dashboard, which has its own page at drop, is not
 * enabled.
 */
function drop_suite_front_door() {
  foreach (_drop_suite_nav_links() as $link) {
    if ($link['path'] !== '<front>' && $link['path'] !== 'drop') {
      backdrop_goto($link['path']);
    }
  }
  backdrop_access_denied();
}

/**
 * Settings dashboard — shows links to all Drop module settings pages.
 *
 * Invokes hook_drop_settings_info() to collect settings page definitions
 * from all enabled modules.
 */
function drop_suite_settings_dashboard() {
  backdrop_set_title(t('Drop Suite Settings'));

  $items = module_invoke_all('drop_settings_info');

  // Sort by weight.
  uasort($items, function($a, $b) {
    $wa = isset($a['weight']) ? $a['weight'] : 0;
    $wb = isset($b['weight']) ? $b['weight'] : 0;
    return $wa - $wb;
  });

  // Filter by permission.
  global $user;
  $items = array_filter($items, function($item) use ($user) {
    if (empty($item['permission'])) {
      return TRUE;
    }
    return user_access($item['permission'], $user);
  });

  if (empty($items)) {
    return '<p>' . t('No settings pages are available.') . '</p>';
  }

  $output = '<div class="drop-settings-dashboard">';

  foreach ($items as $key => $item) {
    $classes = array('drop-settings-card');
    if (!empty($item['class'])) {
      foreach ((array) $item['class'] as $c) {
        $classes[] = $c;
      }
    }
    $output .= '<div class="' . implode(' ', array_map('check_plain', $classes)) . '">';
    $output .= '<h3>' . l(check_plain($item['title']), $item['path']) . '</h3>';
    if (!empty($item['description'])) {
      $output .= '<p>' . check_plain($item['description']) . '</p>';
    }
    if (!empty($item['dismiss_path'])) {
      $output .= '<p>' . l(t('Dismiss'), $item['dismiss_path'], array(
        'query' => array('token' => backdrop_get_token('drop_suite_dismiss_start_prompt')),
      )) . '</p>';
    }
    $output .= '</div>';
  }

  $output .= '</div>';

  // Entity types section.
  $entity_types = _drop_suite_fieldable_entity_types();
  if (!empty($entity_types) && user_access('administer drop entities')) {
    $output .= '<div class="drop-settings-footer">';
    $output .= '<h3>' . t('Entity Types') . '</h3>';
    $output .= '<p>' . t('Manage custom fields and display settings for Drop Suite entities.') . '</p>';
    $output .= '<div class="drop-settings-dashboard">';
    foreach ($entity_types as $type_info) {
      $output .= '<div class="drop-settings-card">';
      $link_path = $type_info['path'] . '/fields';
      if (menu_get_item($type_info['path'])) {
        $link_path = $type_info['path'];
      }
      $output .= '<h3>' . l(check_plain($type_info['label']), $link_path) . '</h3>';
      if (!empty($type_info['description'])) {
        $output .= '<p>' . check_plain($type_info['description']) . '</p>';
      }
      $output .= '</div>';
    }
    $output .= '</div>';
    $output .= '</div>';
  }

  // Also link to permissions.
  if (user_access('administer permissions')) {
    $output .= '<div class="drop-settings-footer">';
    $output .= '<p>' . l(t('Drop Suite permissions'), 'admin/drop/permissions') . '</p>';
    $output .= '</div>';
  }

  return $output;
}

/**
 * Discovers all fieldable Drop Suite entity types with bundle admin paths.
 *
 * @return array
 *   Array of entity type info, each with 'label', 'path', and 'description'.
 */
function _drop_suite_fieldable_entity_types() {
  $all_info = entity_get_info();
  $drop_modules = array('drop_suite', 'drop_crm', 'drop_tickets', 'drop_tasks', 'dropgoals', 'drop_time', 'drop_docs');

  $types = array();
  foreach ($all_info as $entity_type => $info) {
    if (empty($info['fieldable'])) {
      continue;
    }
    // Only include entities owned by Drop Suite modules.
    if (empty($info['module']) || !in_array($info['module'], $drop_modules)) {
      continue;
    }

    // Collect unique bundle admin paths.
    if (!empty($info['bundles'])) {
      foreach ($info['bundles'] as $bundle_name => $bundle_info) {
        if (empty($bundle_info['admin']['path'])) {
          continue;
        }
        $path = $bundle_info['admin']['path'];
        // For entities with multiple bundles (like crm_contact), list each bundle.
        $label = $info['label'];
        if (count($info['bundles']) > 1) {
          $label = $bundle_info['label'];
        }
        $types[$entity_type . '_' . $bundle_name] = array(
          'label' => $label,
          'path' => $path,
          'description' => isset($info['description']) ? $info['description'] : '',
        );
      }
    }
  }

  // Sort alphabetically by label.
  uasort($types, function($a, $b) {
    return strcmp($a['label'], $b['label']);
  });

  return $types;
}

// ---------------------------------------------------------------------------
// Meeting agenda page
// ---------------------------------------------------------------------------

/**
 * Page callback for drop/meeting.
 *
 * Shows all tasks and tickets tagged "Meeting" so the user can review agenda
 * items before a meeting. Each item has actions to remove the tag (addressed)
 * or keep it for a future meeting.
 *
 * Tickets are grouped by project (a project is a team's work), and a Project
 * filter, which starts on My projects for people in a project team, picks one
 * team's agenda. Tasks have no project, so they show only when the filter is
 * not set to one project.
 */
function drop_suite_meeting_page() {
  backdrop_set_title(t('Meeting Agenda'));

  $meeting_tid = _drop_suite_meeting_tag_tid();
  if (!$meeting_tid) {
    return '<p>' . t('No "Meeting" tag exists yet. Tag a task or ticket with "Meeting" to start building your agenda.') . '</p>';
  }

  // Project filter: a project ID, 'mine' (My projects, Drop Teams) or 'all'.
  // It needs the ticket list's helpers, so without Drop Tickets there is no
  // filter and every item shows.
  $has_filter = module_exists('drop_tickets') && function_exists('drop_tickets_project_param');
  $pid_param = '';
  if ($has_filter) {
    $pid_param = isset($_GET['pid']) ? drop_tickets_project_param($_GET['pid']) : drop_tickets_project_param_default();
  }

  // Load postponed items (site-wide: one list shared by everyone).
  $postponed = state_get('drop_meeting_postponed', array());
  $now = REQUEST_TIME;

  $items = array();
  $hidden = array();

  // Gather tasks tagged "Meeting".
  if (module_exists('drop_tasks') && !is_int($pid_param)) {
    $query = db_select('drop_task', 't')
      ->fields('t', array('tid', 'title', 'status', 'priority', 'due_date'));
    $query->join('field_data_field_drop_tags', 'ft', "ft.entity_id = t.tid AND ft.entity_type = 'drop_task' AND ft.deleted = 0");
    $query->condition('ft.field_drop_tags_tid', $meeting_tid);
    $query->condition('t.status', 'pending');
    $query->orderBy('t.priority', 'DESC');
    $query->orderBy('t.due_date', 'ASC');
    $result = $query->execute();
    foreach ($result as $row) {
      $key = 'drop_task-' . $row->tid;
      $is_postponed = isset($postponed[$key]) && $postponed[$key] > $now;
      $target = $is_postponed ? 'hidden' : 'items';
      ${$target}[] = array(
        'type'        => 'task',
        'id'          => $row->tid,
        'entity_type' => 'drop_task',
        'title'       => $row->title,
        'priority'    => $row->priority,
        'due_date'    => $row->due_date,
        'path'        => 'drop/tasks',
        'status'      => $row->status,
        'label'       => '',
      );
    }
  }

  // Gather tickets tagged "Meeting".
  if (module_exists('drop_tickets')) {
    $active_statuses = function_exists('drop_tickets_active_statuses')
      ? drop_tickets_active_statuses()
      : array();
    $query = db_select('drop_ticket', 'tk')
      ->addTag('drop_ticket_access')
      ->fields('tk', array('tid', 'title', 'status', 'priority', 'pid', 'ticket_number'));
    $query->join('field_data_field_drop_tags', 'ft', "ft.entity_id = tk.tid AND ft.entity_type = 'drop_ticket' AND ft.deleted = 0");
    $query->condition('ft.field_drop_tags_tid', $meeting_tid);
    if ($has_filter) {
      drop_tickets_project_param_apply($query, $pid_param, 'tk.pid');
    }
    if (!empty($active_statuses)) {
      $query->condition('tk.status', $active_statuses, 'IN');
    }
    $query->orderBy('tk.priority', 'DESC');
    $query->orderBy('tk.tid', 'DESC');
    $result = $query->execute();

    // Load project prefixes for ticket labels.
    $pids = array();
    $rows = array();
    foreach ($result as $row) {
      $rows[] = $row;
      if ($row->pid) {
        $pids[$row->pid] = $row->pid;
      }
    }
    $prefixes = array();
    if ($pids) {
      $projects = db_select('drop_project', 'p')
        ->fields('p', array('pid', 'prefix'))
        ->condition('pid', $pids, 'IN')
        ->execute()
        ->fetchAllKeyed();
      $prefixes = $projects;
    }

    foreach ($rows as $row) {
      $key = 'drop_ticket-' . $row->tid;
      $is_postponed = isset($postponed[$key]) && $postponed[$key] > $now;
      $prefix = isset($prefixes[$row->pid]) ? $prefixes[$row->pid] : '';
      $ticket_label = $prefix ? $prefix . '-' . $row->ticket_number : '#' . $row->ticket_number;
      $target = $is_postponed ? 'hidden' : 'items';
      ${$target}[] = array(
        'type'        => 'ticket',
        'id'          => $row->tid,
        'entity_type' => 'drop_ticket',
        'title'       => $row->title,
        'priority'    => $row->priority,
        'due_date'    => NULL,
        'path'        => 'drop/tickets/' . $row->tid,
        'status'      => $row->status,
        'label'       => $ticket_label,
        'pid'         => (int) $row->pid,
      );
    }
  }

  $token = backdrop_get_token('drop_meeting');

  backdrop_add_css(backdrop_get_path('module', 'drop_suite') . '/drop_suite.meeting.css');

  // The Project filter, when there is more than one project to choose from.
  $filter_html = '';
  if ($has_filter) {
    $filter_projects = drop_suite_project_options();
    if (count($filter_projects) > 1) {
      $filter_html = '<form method="get" action="' . url('drop/meeting') . '" class="drop-meeting-filter">'
        . '<select name="pid" class="drop-meeting-filter-select" onchange="this.form.submit()" title="' . check_plain(t('Project')) . '" aria-label="' . check_plain(t('Project')) . '">'
        . drop_tickets_project_filter_options_html($pid_param, $filter_projects)
        . '</select><noscript><button type="submit">' . t('Show') . '</button></noscript></form>';
    }
  }
  $filtered = ($pid_param !== '' && $pid_param !== 'all');

  if (empty($items) && empty($hidden)) {
    $empty = $filtered
      ? t('No agenda items for these projects. Tag a ticket with "Meeting" and it will appear here.')
      : t('No agenda items. Tag a task or ticket with "Meeting" and it will appear here.');
    return '<div class="drop-meeting-agenda">' . $filter_html . '<p>' . $empty . '</p></div>';
  }

  // Render the agenda.
  $output = $filter_html;
  if (empty($items)) {
    $output .= '<p>' . t('No agenda items right now. Everything tagged "Meeting" is postponed.') . '</p>';
  }

  // Separate by type.
  $tasks   = array_filter($items, function($i) { return $i['type'] === 'task'; });
  $tickets = array_filter($items, function($i) { return $i['type'] === 'ticket'; });

  if ($tasks) {
    $output .= '<h3>' . t('Tasks') . '</h3>';
    $output .= '<div class="drop-meeting-items">';
    foreach ($tasks as $item) {
      $output .= _drop_suite_meeting_item_row($item, $token);
    }
    $output .= '</div>';
  }

  // Tickets are grouped by project, one heading each, projects in name order.
  if ($tickets) {
    $group_pids = array_unique(array_filter(array_column($tickets, 'pid')));
    $names = $group_pids
      ? db_select('drop_project', 'p')->fields('p', array('pid', 'name'))->condition('p.pid', $group_pids, 'IN')->execute()->fetchAllKeyed()
      : array();
    $groups = array();
    foreach ($tickets as $item) {
      $groups[$item['pid']][] = $item;
    }
    uksort($groups, function($a, $b) use ($names) {
      // Tickets with no project last.
      $na = isset($names[$a]) ? backdrop_strtolower($names[$a]) : "\xff";
      $nb = isset($names[$b]) ? backdrop_strtolower($names[$b]) : "\xff";
      return strcmp($na, $nb);
    });
    foreach ($groups as $group_pid => $group_items) {
      $heading = isset($names[$group_pid]) ? check_plain($names[$group_pid]) : t('No project');
      $output .= '<h3>' . $heading . ' <span class="drop-meeting-count">' . count($group_items) . '</span></h3>';
      $output .= '<div class="drop-meeting-items">';
      foreach ($group_items as $item) {
        $output .= _drop_suite_meeting_item_row($item, $token);
      }
      $output .= '</div>';
    }
  }

  // Postponed items, each with an Undo link that puts it back on the agenda.
  if ($hidden) {
    $output .= '<details class="drop-meeting-postponed">';
    $output .= '<summary>' . t('Postponed (@count)', array('@count' => count($hidden))) . '</summary>';
    $output .= '<div class="drop-meeting-items drop-meeting-items--postponed">';
    foreach ($hidden as $item) {
      $entity_key = $item['entity_type'] . '-' . $item['id'];
      $undo_url = url('drop/meeting/unpostpone/' . $entity_key, array(
        'query' => array('token' => $token) + backdrop_get_destination(),
      ));
      $until = $postponed[$entity_key];
      $output .= '<div class="drop-meeting-item drop-meeting-item--postponed">'
        . '<span class="drop-meeting-type drop-meeting-type--' . $item['type'] . '">'
        . ($item['type'] === 'ticket' ? check_plain($item['label']) : t('Task'))
        . '</span>'
        . '<span class="drop-meeting-title">' . l($item['title'], $item['path']) . '</span>'
        . ' <span class="drop-meeting-due">' . t('Back on the agenda @date', array('@date' => format_date($until, 'short'))) . '</span>'
        . '<span class="drop-meeting-actions"><a href="' . $undo_url . '" class="drop-meeting-action drop-meeting-action--undo">' . t('Undo') . '</a></span>'
        . '</div>';
    }
    $output .= '</div></details>';
  }

  return '<div class="drop-meeting-agenda">' . $output . '</div>';
}

/**
 * Renders a single meeting agenda item row.
 *
 * @param array $item
 *   Item array with keys: type, id, entity_type, title, priority, path, label.
 * @param string $token
 *   CSRF token for the remove action.
 *
 * @return string
 *   HTML for the row.
 */
function _drop_suite_meeting_item_row($item, $token) {
  $priority_labels = drop_suite_priority_labels();
  $priority_class = '';
  $priority_text = '';
  if (isset($item['priority']) && $item['priority'] > 0) {
    $priority_names = array(1 => 'low', 2 => 'normal', 3 => 'high', 4 => 'critical');
    $pname = isset($priority_names[$item['priority']]) ? $priority_names[$item['priority']] : 'normal';
    $priority_class = 'drop-priority-' . $pname;
    $priority_text = isset($priority_labels[$item['priority']]) ? $priority_labels[$item['priority']] : '';
  }

  $title_link = l($item['title'], $item['path']);
  $type_badge = '<span class="drop-meeting-type drop-meeting-type--' . $item['type'] . '">'
    . ($item['type'] === 'ticket' ? check_plain($item['label']) : t('Task'))
    . '</span>';

  $due_html = '';
  if (!empty($item['due_date'])) {
    $due_html = ' <span class="drop-meeting-due">' . t('Due @date', array('@date' => format_date(strtotime($item['due_date']), 'short'))) . '</span>';
  }

  // Come back to the same page, with the Project filter as it was.
  $entity_key = $item['entity_type'] . '-' . $item['id'];
  $remove_url = url('drop/meeting/remove-tag/' . $entity_key, array(
    'query' => array('token' => $token) + backdrop_get_destination(),
  ));
  $postpone_url = url('drop/meeting/postpone/' . $entity_key, array(
    'query' => array('token' => $token) + backdrop_get_destination(),
  ));
  $actions = '<span class="drop-meeting-actions">'
    . '<a href="' . $postpone_url . '" class="drop-meeting-action drop-meeting-action--postpone" title="' . t('Postpone — hide until next meeting') . '">'
    . icon('clock', array('attributes' => array('width' => 18, 'height' => 18)))
    . '</a>'
    . '<a href="' . $remove_url . '" class="drop-meeting-action drop-meeting-action--done" title="' . t('Addressed — remove from agenda') . '">'
    . icon('check-circle', array('attributes' => array('width' => 18, 'height' => 18)))
    . '</a>'
    . '</span>';

  $row_class = 'drop-meeting-item';
  if ($priority_class) {
    $row_class .= ' ' . $priority_class;
  }

  return '<div class="' . $row_class . '">'
    . $type_badge
    . '<span class="drop-meeting-title">' . $title_link . '</span>'
    . ($priority_text ? ' <span class="drop-meeting-priority ' . $priority_class . '">' . check_plain($priority_text) . '</span>' : '')
    . $due_html
    . $actions
    . '</div>';
}

/**
 * Finds the taxonomy term ID for the "Meeting" tag, or NULL if it doesn't exist.
 *
 * @return int|null
 */
function _drop_suite_meeting_tag_tid() {
  $vocab = taxonomy_vocabulary_machine_name_load('drop_tags');
  if (!$vocab) {
    return NULL;
  }
  $tid = db_select('taxonomy_term_data', 't')
    ->fields('t', array('tid'))
    ->condition('t.vocabulary', $vocab->machine_name)
    ->condition('t.name', 'Meeting')
    ->execute()
    ->fetchField();
  return $tid ?: NULL;
}

/**
 * Page callback: removes the "Meeting" tag from an entity.
 *
 * Path: drop/meeting/remove-tag/{entity_type}-{entity_id}
 *
 * @param string $entity_key
 *   In the format "entity_type-entity_id", e.g. "drop_task-42".
 */
function drop_suite_meeting_remove_tag($entity_key) {
  if (!backdrop_valid_token($_GET['token'], 'drop_meeting')) {
    backdrop_access_denied();
    return;
  }

  $parts = explode('-', $entity_key, 2);
  if (count($parts) !== 2) {
    backdrop_not_found();
    return;
  }
  list($entity_type, $entity_id) = $parts;
  $entity_id = (int) $entity_id;

  $meeting_tid = _drop_suite_meeting_tag_tid();
  if (!$meeting_tid || !$entity_id) {
    backdrop_goto('drop/meeting');
    return;
  }

  // Remove the meeting tag from the field data table.
  db_delete('field_data_field_drop_tags')
    ->condition('entity_type', $entity_type)
    ->condition('entity_id', $entity_id)
    ->condition('field_drop_tags_tid', $meeting_tid)
    ->execute();

  // Also clean the revision table if it exists.
  if (db_table_exists('field_revision_field_drop_tags')) {
    db_delete('field_revision_field_drop_tags')
      ->condition('entity_type', $entity_type)
      ->condition('entity_id', $entity_id)
      ->condition('field_drop_tags_tid', $meeting_tid)
      ->execute();
  }

  // Clear the entity cache so the change is visible.
  entity_get_controller($entity_type)->resetCache(array($entity_id));

  backdrop_set_message(t('Removed from meeting agenda.'));
  backdrop_goto('drop/meeting');
}

/**
 * Page callback: postpones a meeting agenda item for 6 hours.
 *
 * Path: drop/meeting/postpone/{entity_type}-{entity_id}
 *
 * @param string $entity_key
 *   In the format "entity_type-entity_id", e.g. "drop_task-42".
 */
function drop_suite_meeting_postpone($entity_key) {
  if (!isset($_GET['token']) || !backdrop_valid_token($_GET['token'], 'drop_meeting')) {
    backdrop_access_denied();
    return;
  }

  // Validate the key format.
  $parts = explode('-', $entity_key, 2);
  if (count($parts) !== 2 || !in_array($parts[0], array('drop_task', 'drop_ticket'))) {
    backdrop_not_found();
    return;
  }

  $postponed = state_get('drop_meeting_postponed', array());

  // Clean up expired entries while we're here.
  $now = REQUEST_TIME;
  foreach ($postponed as $key => $expires) {
    if ($expires <= $now) {
      unset($postponed[$key]);
    }
  }

  // Postpone for 6 hours.
  $postponed[$entity_key] = $now + (6 * 3600);
  state_set('drop_meeting_postponed', $postponed);

  backdrop_set_message(t('Postponed until next meeting.'));
  backdrop_goto('drop/meeting');
}

/**
 * Page callback: puts a postponed meeting agenda item back on the agenda.
 *
 * Path: drop/meeting/unpostpone/{entity_type}-{entity_id}
 *
 * @param string $entity_key
 *   In the format "entity_type-entity_id", e.g. "drop_task-42".
 */
function drop_suite_meeting_unpostpone($entity_key) {
  if (!isset($_GET['token']) || !backdrop_valid_token($_GET['token'], 'drop_meeting')) {
    backdrop_access_denied();
    return;
  }

  $parts = explode('-', $entity_key, 2);
  if (count($parts) !== 2 || !in_array($parts[0], array('drop_task', 'drop_ticket'))) {
    backdrop_not_found();
    return;
  }

  $postponed = state_get('drop_meeting_postponed', array());
  unset($postponed[$entity_key]);
  state_set('drop_meeting_postponed', $postponed);

  backdrop_set_message(t('Back on the meeting agenda.'));
  backdrop_goto('drop/meeting');
}

/**
 * Wraps content in a narrow-width container using the configured max-width.
 *
 * @param string $content
 *   The HTML content to wrap.
 * @param string $extra_class
 *   Optional additional CSS class for the wrapper.
 *
 * @return string
 *   The wrapped HTML.
 */
function _drop_suite_narrow_wrap($content, $extra_class = '') {
  $width = config_get('drop_suite.settings', 'narrow_page_width');
  if (empty($width)) {
    $class = 'drop-narrow-page';
    if ($extra_class) {
      $class .= ' ' . $extra_class;
    }
    return '<div class="' . $class . '">' . $content . '</div>';
  }

  $class = 'drop-narrow-page';
  if ($extra_class) {
    $class .= ' ' . $extra_class;
  }
  return '<div class="' . $class . '" style="max-width: ' . (int) $width . 'px; margin: 0 auto;">' . $content . '</div>';
}

// ---------------------------------------------------------------------------
// Home page navigation setup
// ---------------------------------------------------------------------------
// (Home page navigation code moved to drop_start in phase 5 of the wizard
//  build. The /drop/settings/home-nav route now 301-redirects to the
//  corresponding wizard step. See drop_start.wizard.inc.)
// ---------------------------------------------------------------------------

