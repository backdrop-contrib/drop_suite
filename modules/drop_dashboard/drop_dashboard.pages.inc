<?php
/**
 * @file
 * Page callbacks for Drop Dashboard.
 */

/**
 * Page callback: the dashboard (/drop).
 *
 * Almost everything on the dashboard is a block placed on the drop_dashboard
 * layout (Drop Tickets, Drop Tasks, Drop CRM, Drop Bridge and Drop Tickets'
 * work summary each provide their own). What the page itself adds is the
 * recent updates (when Drop Updates is on) and links to the person's
 * account and the settings.
 *
 * @return array
 *   A render array.
 */
function drop_dashboard_page() {
  global $user;

  backdrop_set_title(t('Dashboard'));

  $output = array(
    '#attached' => array(
      'css' => array(backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css'),
    ),
  );

  // ---- Drop Updates: Recent updates section --------------------------
  if (module_exists('drop_updates') && user_access('view drop updates')) {
    $recent_html = _drop_dashboard_render_recent_updates($user);
    if ($recent_html) {
      $output['recent_updates'] = array(
        '#markup' => $recent_html,
        '#weight' => 5,
        '#attached' => array(
          'css' => array(backdrop_get_path('module', 'drop_updates') . '/css/drop_updates.css'),
        ),
      );
    }
  }

  $links = array(l(t('My settings'), 'user/' . $user->uid . '/edit', drop_suite_return_link_options()));
  if (user_access('administer site configuration')) {
    $links[] = l(t('Settings'), 'drop/settings');
  }
  $output['footer_links'] = array(
    '#markup' => '<p class="drop-dashboard-links">' . implode(' &nbsp;·&nbsp; ', $links) . '</p>',
    '#weight' => 10,
  );

  return $output;
}

/**
 * Renders the "Recent updates" panel for the /drop dashboard.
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

    $classes = array('drop-bridge-recent-updates__item');
    if (!isset($seen[$id])) {
      $classes[] = 'is-unread';
    }

    $items_html .= l(
      '<span class="drop-bridge-recent-updates__author">' . check_plain($name) . '</span>'
      . '<span class="drop-bridge-recent-updates__time">' . check_plain($time) . '</span>'
      . '<div class="drop-bridge-recent-updates__preview">' . check_plain($plain) . '</div>',
      'drop/updates',
      array(
        'html' => TRUE,
        'fragment' => 'u-' . (int) $id,
        'attributes' => array('class' => $classes),
      )
    );
  }

  $header = '<div class="drop-bridge-section-header"><h3>' . t('Recent updates') . '</h3>'
    . l(t('View all →'), 'drop/updates', array('attributes' => array('class' => array('drop-bridge-section-more'))))
    . '</div>';

  return '<div class="drop-bridge-recent-updates">' . $header . $items_html . '</div>';
}
