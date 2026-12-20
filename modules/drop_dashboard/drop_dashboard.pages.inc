<?php
/**
 * @file
 * Page callbacks for Drop Dashboard.
 */

// ---------------------------------------------------------------------------
// Daily list
// ---------------------------------------------------------------------------

/**
 * Page callback: unified daily to-do list.
 *
 * Pulls pending items from whichever of DropTasks and Drop CRM are enabled.
 * Items are sorted with overdue first (oldest first), then due today.
 * Tickets, notifications and the calendar are blocks on the dashboard
 * layout, not part of this list.
 *
 * @return array
 *   A render array.
 */
function drop_dashboard_daily_list() {
  global $user;

  backdrop_set_title(t('Dashboard'));

  // Determine "today" in the site's configured timezone.
  $site_tz_name = config_get('system.date', 'default_timezone') ?: date_default_timezone_get();
  $site_tz      = new DateTimeZone($site_tz_name);
  $now          = new DateTime('now', $site_tz);
  $today_str    = $now->format('Y-m-d');

  // Support viewing a different date via ?date=YYYY-MM-DD.
  $view_date = NULL;
  if (!empty($_GET['date']) && preg_match('/^\d{4}-\d{2}-\d{2}$/', $_GET['date']) && $_GET['date'] !== $today_str) {
    $view_date = $_GET['date'];
  }

  $active_date = $view_date ?: $today_str;
  $is_preview  = !empty($view_date) && $view_date > $today_str;
  $is_past     = !empty($view_date) && $view_date < $today_str;

  $today_start = (new DateTime($active_date . ' 00:00:00', $site_tz))->getTimestamp();
  $today_end   = (new DateTime($active_date . ' 23:59:59', $site_tz))->getTimestamp();

  $items = array();

  // Habits (formerly Goals) are left out until Drop Habits has a block.

  // ---- DropTasks: pending tasks due on/before the active date -------------
  if (module_exists('droptasks')) {
    $task_q = db_select('drop_task', 't')
      ->fields('t')
      ->condition('t.status', 'pending')
      ->isNotNull('t.due_date')
      ->orderBy('t.due_date', 'ASC')
      ->distinct();
    $task_q->leftJoin('drop_task_assignee', 'ta', 'ta.tid = t.tid AND ta.uid = :tuid', array(':tuid' => $user->uid));
    $or = db_or()
      ->condition('t.uid', $user->uid)
      ->isNotNull('ta.uid');
    $task_q->condition($or);

    if ($is_preview) {
      $task_q->condition('t.due_date', $today_start, '>=');
      $task_q->condition('t.due_date', $today_end,   '<=');
    }
    else {
      $task_q->condition('t.due_date', $today_end, '<=');
    }

    $task_results = $task_q->execute()->fetchAllAssoc('tid');

    if ($task_results) {
      $tasks = entity_load('drop_task', array_keys($task_results));
      foreach ($tasks as $tid => $task) {
        $overdue = !$is_preview && ($task->due_date < $today_start);
        $items[] = array(
          'type'      => 'task',
          'label'     => $task->title,
          'due'       => $task->due_date,
          'overdue'   => $overdue,
          'done_url'  => ($is_preview) ? NULL : 'drop/task/' . $tid . '/done',
          'view_url'  => 'drop/tasks/' . $tid,
          'sort_key'  => $overdue ? 0 : 1,
          'sort_date' => $task->due_date,
        );
      }
    }
  }

  // ---- Drop CRM: planned activities due on/before the active date ----------
  if (module_exists('drop_crm') && user_access('access crm')) {
    $act_q = db_select('crm_activity', 'a')
      ->fields('a')
      ->condition('a.status', 'planned')
      // Only the person's own: an activity records who created it, and has no
      // assignee.
      ->condition('a.uid', $user->uid)
      ->isNotNull('a.due_date')
      ->orderBy('a.due_date', 'ASC');

    if ($is_preview) {
      $act_q->condition('a.due_date', $today_start, '>=');
      $act_q->condition('a.due_date', $today_end,   '<=');
    }
    else {
      $act_q->condition('a.due_date', $today_end, '<=');
    }

    $act_results = $act_q->execute()->fetchAllAssoc('aid');

    if ($act_results) {
      $activities = entity_load('crm_activity', array_keys($act_results));
      foreach ($activities as $aid => $activity) {
        $overdue = !$is_preview && ($activity->due_date < $today_start);
        $items[] = array(
          'type'      => 'activity',
          'label'     => $activity->subject,
          'due'       => $activity->due_date,
          'overdue'   => $overdue,
          'done_url'  => ($is_preview) ? NULL : 'drop/activity/' . $aid . '/done',
          'view_url'  => 'drop/crm/activity/' . $aid,
          'sort_key'  => $overdue ? 0 : 1,
          'sort_date' => $activity->due_date,
        );
      }
    }
  }

  // Tickets, notifications and the calendar are blocks (Drop Tickets: "My
  // tickets" and "My notifications"; DropBridge: "Calendar"), placed on the
  // drop_dashboard layout.

  // Sort: overdue (sort_key=0) first by date, then due today
  // (sort_key=1) by date.
  usort($items, '_drop_dashboard_sort_items');

  $output = array(
    '#attached' => array(
      'css' => array(backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css'),
    ),
  );

  $output['daily_list'] = array(
    '#theme'        => 'drop_dashboard_daily_list',
    '#items'        => $items,
    '#preview_date' => $view_date,
    '#is_past'      => $is_past,
    '#weight'       => 0,
  );

  // ---- DropUpdates: Recent Team Updates section --------------------------
  if (module_exists('dropupdates') && user_access('view drop updates')) {
    $recent_html = _drop_dashboard_render_recent_updates($user);
    if ($recent_html) {
      $output['recent_updates'] = array(
        '#markup' => $recent_html,
        '#weight' => 5,
        '#attached' => array(
          'css' => array(backdrop_get_path('module', 'dropupdates') . '/css/dropupdates.css'),
        ),
      );
    }
  }

  return $output;
}

/**
 * Renders the "Recent Team Updates" panel for the /drop dashboard.
 *
 * @param object $viewer
 *   The current user account.
 *
 * @return string|false
 *   HTML markup, or FALSE if there's nothing to show.
 */
function _drop_dashboard_render_recent_updates($viewer) {
  $ids = db_select('drop_update', 'u')
    ->fields('u', array('uid_post'))
    ->condition('u.uid', $viewer->uid, '<>')
    ->orderBy('u.created', 'DESC')
    ->range(0, 5)
    ->execute()
    ->fetchCol();

  if (empty($ids)) {
    return FALSE;
  }

  $updates = entity_load('drop_update', $ids);

  $seen = array();
  if ($viewer->uid) {
    $seen = db_select('drop_update_view', 'v')
      ->fields('v', array('uid_post'))
      ->condition('v.uid_post', $ids, 'IN')
      ->condition('v.uid', $viewer->uid)
      ->execute()
      ->fetchCol();
    $seen = array_flip($seen);
  }

  $items_html = '';
  foreach ($ids as $id) {
    if (empty($updates[$id])) {
      continue;
    }
    $u = $updates[$id];
    $author = user_load($u->uid);
    $name   = $author ? user_format_name($author) : t('Someone');
    $time   = format_date($u->created, 'custom', 'M j, g:i a');

    $plain = trim(strip_tags($u->body));
    $plain = preg_replace('/\s+/', ' ', $plain);
    if (backdrop_strlen($plain) > 140) {
      $plain = backdrop_substr($plain, 0, 140) . '…';
    }

    $classes = array('dropbridge-recent-updates__item');
    if (!isset($seen[$id])) {
      $classes[] = 'is-unread';
    }

    $items_html .= l(
      '<span class="dropbridge-recent-updates__author">' . check_plain($name) . '</span>'
      . '<span class="dropbridge-recent-updates__time">' . check_plain($time) . '</span>'
      . '<div class="dropbridge-recent-updates__preview">' . check_plain($plain) . '</div>',
      'drop/updates',
      array(
        'html' => TRUE,
        'fragment' => 'u-' . (int) $id,
        'attributes' => array('class' => $classes),
      )
    );
  }

  $header = '<div class="dropbridge-section-header"><h3>' . t('Recent Team Updates') . '</h3>'
    . l(t('View all →'), 'drop/updates', array('attributes' => array('class' => array('dropbridge-section-more'))))
    . '</div>';

  return '<div class="dropbridge-recent-updates">' . $header . $items_html . '</div>';
}

/**
 * usort() comparator for daily list items.
 */
function _drop_dashboard_sort_items($a, $b) {
  if ($a['sort_key'] !== $b['sort_key']) {
    return $a['sort_key'] - $b['sort_key'];
  }
  return $a['sort_date'] - $b['sort_date'];
}

/**
 * Theme function: render the unified daily list as a grouped grid.
 *
 * Tasks and CRM Activities appear in a responsive grid, each in their own
 * card. Empty sections are omitted.
 *
 * @param array $variables
 *   - items: array of item arrays (type, label, due, overdue, done_url, view_url).
 *   - preview_date: optional preview date string.
 *
 * @return string
 *   Rendered HTML.
 */
function theme_drop_dashboard_daily_list($variables) {
  $items        = $variables['items'];
  $preview_date = $variables['preview_date'];
  $is_past      = !empty($variables['is_past']);
  $is_preview   = !empty($preview_date) && !$is_past;

  $today_str     = date('Y-m-d');
  $yesterday_str = date('Y-m-d', strtotime('-1 day'));
  $tomorrow_str  = date('Y-m-d', strtotime('+1 day'));

  $display_date = $preview_date ?: $today_str;
  $date_heading = format_date(strtotime($display_date), 'custom', 'l, F j, Y');

  if ($is_preview) {
    $html  = '<div class="dropbridge-preview-banner">';
    $html .= t('Preview — items are read-only until the day arrives.');
    $html .= ' ' . l(t('← Back to today'), 'drop');
    $html .= '</div>';
    $html .= '<h2 class="dropbridge-date dropbridge-date--preview">' . check_plain($date_heading) . '</h2>';
  }
  elseif ($is_past) {
    $html  = '<h2 class="dropbridge-date dropbridge-date--past">' . check_plain($date_heading) . '</h2>';
    $html .= '<p class="dropbridge-date-nav">';
    $prev_str = date('Y-m-d', strtotime($preview_date . ' -1 day'));
    $html .= l('← ' . date('M j', strtotime($prev_str)), 'drop', array('query' => array('date' => $prev_str)));
    $html .= ' &nbsp; ';
    $html .= l(t('Today →'), 'drop');
    $html .= '</p>';
  }
  else {
    $html  = '<h2 class="dropbridge-date">' . check_plain($date_heading) . '</h2>';
    $html .= '<p class="dropbridge-date-nav">'
      . l('← ' . date('M j', strtotime($yesterday_str)), 'drop', array('query' => array('date' => $yesterday_str)))
      . ' &nbsp; '
      . l(date('M j', strtotime($tomorrow_str)) . ' →', 'drop', array('query' => array('date' => $tomorrow_str)))
      . '</p>';
  }

  if (empty($items)) {
    if ($is_past) {
      $html .= '<p class="dropbridge-empty">' . t('No pending items found for this day.') . '</p>';
    }
    elseif ($is_preview) {
      $html .= '<p class="dropbridge-empty">' . t('Nothing scheduled for this day yet.') . '</p>';
    }
    else {
      $html .= '<p class="dropbridge-empty">' . t("You're all caught up. Nothing left to do today.") . '</p>';
    }
  }
  else {
    $groups = array(
      'task'     => array('label' => t('Tasks'),      'add_url' => 'drop/tasks/add'),
      'activity' => array('label' => t('Activities'), 'add_url' => 'drop/crm/activities/add'),
    );
    foreach ($groups as $type => $info) {
      $groups[$type]['items'] = array();
    }
    foreach ($items as $item) {
      $type = $item['type'];
      if (isset($groups[$type])) {
        $groups[$type]['items'][] = $item;
      }
    }

    $action_types = array('task', 'activity');
    $action_html  = '';
    foreach ($action_types as $type) {
      if (!empty($groups[$type]['items'])) {
        $action_html .= _drop_dashboard_render_section(
          $type,
          $groups[$type]['label'],
          $groups[$type]['items'],
          $groups[$type]['add_url']
        );
      }
    }
    if ($action_html) {
      $html .= '<div class="dropbridge-grid">' . $action_html . '</div>';
    }

    $count = count($items);
    if ($count > 0) {
      $html .= '<p class="dropbridge-count">'
        . format_plural($count, '1 actionable item.', '@count actionable items.')
        . '</p>';
    }
  }

  // Module quick-links.
  $module_links = array();
  if (module_exists('droptasks')) {
    $module_links[] = l(t('Tasks'), 'drop/tasks');
  }
  if (module_exists('drop_crm')) {
    $module_links[] = l(t('CRM'), 'drop/crm');
  }
  if ($module_links) {
    $html .= '<p class="dropbridge-module-links">' . implode(' &nbsp;·&nbsp; ', $module_links) . '</p>';
  }
  global $user;
  $footer_links = array();
  $footer_links[] = l(t('My Account'), 'user/' . $user->uid . '/edit');
  if (user_access('administer site configuration')) {
    $footer_links[] = l(t('Settings'), 'drop/settings');
  }
  $html .= '<p class="dropbridge-settings-link">' . implode(' &nbsp;·&nbsp; ', $footer_links) . '</p>';

  return $html;
}

/**
 * Renders a single grouped section card for the daily list grid.
 *
 * @param string $type
 *   Item type: 'task' or 'activity'.
 * @param string $label
 *   Human-readable section heading.
 * @param array $items
 *   The items to render within this section.
 * @param string|null $add_url
 *   Internal path for an "+ Add" link, or NULL for read-only sections.
 *
 * @return string
 *   HTML for one section card.
 */
function _drop_dashboard_render_section($type, $label, array $items, $add_url) {
  $count         = count($items);
  $overdue_count = count(array_filter($items, function($i) { return $i['overdue']; }));

  $html  = '<div class="dropbridge-section dropbridge-section--' . $type . '">';

  $html .= '<div class="dropbridge-section-header">';
  $html .= '<span class="dropbridge-section-title">' . check_plain($label) . '</span>';
  $html .= '<span class="dropbridge-section-count">' . $count . '</span>';
  if ($add_url) {
    $html .= l(t('+ Add'), $add_url, array('attributes' => array('class' => array('dropbridge-section-add'))));
  }
  $html .= '</div>';

  if ($overdue_count > 0) {
    $html .= '<div class="dropbridge-overdue-bar">'
      . format_plural($overdue_count, '1 overdue', '@count overdue')
      . '</div>';
  }

  $html .= '<ul class="dropbridge-section-list">';
  foreach ($items as $item) {
    $overdue    = $item['overdue'];
    $item_class = 'dropbridge-section-item';
    if ($overdue) {
      $item_class .= ' dropbridge-section-item--overdue';
    }

    $html .= '<li class="' . $item_class . '">';
    $html .= '<span class="dropbridge-section-item-body">';

    if (!empty($item['view_url'])) {
      $html .= l(check_plain($item['label']), $item['view_url'], array('html' => TRUE));
    }
    else {
      $html .= check_plain($item['label']);
    }

    if (!empty($item['due'])) {
      $due_label = format_date($item['due'], 'custom', 'M j');
      if ($overdue) {
        $html .= '<span class="dropbridge-item-meta dropbridge-item-meta--overdue">'
          . check_plain($due_label) . ' — ' . t('overdue') . '</span>';
      }
      else {
        $html .= '<span class="dropbridge-item-meta">' . check_plain($due_label) . '</span>';
      }
    }

    $html .= '</span>';

    if (!empty($item['done_url'])) {
      $html .= l(t('Mark done'), $item['done_url'], array(
        'attributes' => array('class' => array('dropbridge-done-link')),
      ));
    }

    $html .= '</li>';
  }
  $html .= '</ul>';
  $html .= '</div>';

  return $html;
}
