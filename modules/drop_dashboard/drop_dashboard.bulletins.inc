<?php
/**
 * @file
 * Bulletin permissions, audiences, display, and delivery.
 */

/**
 * Checks the bulletin viewing permission.
 */
function drop_dashboard_bulletin_view_access($account = NULL) {
  return user_access('access content', $account) && (user_access('view bulletins', $account) || user_access('administer bulletins', $account));
}

/**
 * Checks whether the bulletin form is available and the user can post.
 */
function drop_dashboard_bulletin_add_access() {
  $type = node_type_get_type('drop_bulletin');
  return $type && !$type->disabled &&
    field_info_instance('node', 'drop_bulletin_projects', 'drop_bulletin') &&
    db_table_exists('drop_bulletin_publication') &&
    node_access('create', 'drop_bulletin');
}

/**
 * Returns the project IDs a provider allows, or NULL for unrestricted access.
 *
 * A provider implements hook_drop_bulletin_projects($account) and returns
 * either the accessible project IDs or NULL for access to all projects.
 */
function drop_dashboard_bulletin_allowed_projects($account) {
  $allowed = NULL;
  foreach (module_implements('drop_bulletin_projects') as $module) {
    $ids = module_invoke($module, 'drop_bulletin_projects', $account);
    if (is_array($ids)) {
      $allowed = isset($allowed) ? array_intersect($allowed, $ids) : $ids;
    }
  }
  return $allowed;
}

/**
 * Returns the stored audience, independent of language and active providers.
 */
function drop_dashboard_bulletin_project_ids($node) {
  return array_values(array_unique(array_map('intval', array_column(
    field_get_items('node', $node, 'drop_bulletin_projects') ?: array(),
    'target_id'
  ))));
}

/**
 * Returns project options accessible to the account.
 */
function drop_dashboard_bulletin_project_options($account) {
  if (!module_implements('drop_bulletin_projects')) {
    return array();
  }
  $allowed = drop_dashboard_bulletin_allowed_projects($account);
  if ($allowed === array()) {
    return array();
  }

  $query = db_select('drop_project', 'p')->fields('p', array('pid', 'name'))->orderBy('p.name');
  if (isset($allowed)) {
    $query->condition('p.pid', $allowed, 'IN');
  }
  return $query->execute()->fetchAllKeyed();
}

/**
 * Checks a bulletin audience independent of Backdrop's node-access bypass.
 */
function drop_dashboard_bulletin_audience_access($node, $account) {
  $allowed = drop_dashboard_bulletin_allowed_projects($account);
  $projects = drop_dashboard_bulletin_project_ids($node);
  return !isset($allowed) || !$projects || array_intersect($allowed, $projects);
}

/**
 * Implements hook_node_access().
 */
function drop_dashboard_node_access($node, $op, $account) {
  $type = is_string($node) ? $node : $node->type;
  if ($type !== 'drop_bulletin') {
    return NODE_ACCESS_IGNORE;
  }

  $admin = user_access('administer bulletins', $account);
  $post = user_access('post bulletins', $account);
  if ($op === 'create') {
    return $post || $admin ? NODE_ACCESS_ALLOW : NODE_ACCESS_DENY;
  }
  if (!drop_dashboard_bulletin_audience_access($node, $account)) {
    return NODE_ACCESS_DENY;
  }
  $own = $account->uid && $account->uid == $node->uid;
  if ($op === 'view') {
    $access = ($node->status && drop_dashboard_bulletin_view_access($account)) || (!$node->status && ($admin || ($post && $own)));
  }
  else {
    $access = $admin || ($op === 'update' && $post && $own);
  }
  return $access ? NODE_ACCESS_ALLOW : NODE_ACCESS_DENY;
}

/**
 * Adds the bulletin audience condition without joining or duplicating rows.
 */
function drop_dashboard_bulletin_audience_condition($alias, array $allowed) {
  $restricted = drop_dashboard_bulletin_project_query($alias);
  $access = db_or()->notExists($restricted);
  if ($allowed) {
    $matching = drop_dashboard_bulletin_project_query($alias);
    $matching->condition('a.drop_bulletin_projects_target_id', $allowed, 'IN');
    $access->exists($matching);
  }
  return $access;
}

/**
 * Builds a correlated query for the current audience values of a node.
 */
function drop_dashboard_bulletin_project_query($alias) {
  $query = db_select('field_data_drop_bulletin_projects', 'a');
  $query->addExpression('1');
  return $query
    ->where("a.entity_id = $alias.nid")
    ->condition('a.entity_type', 'node')
    ->condition('a.deleted', 0);
}

/**
 * Implements hook_query_drop_bulletin_access_alter().
 */
function drop_dashboard_query_drop_bulletin_access_alter(QueryAlterableInterface $query) {
  $account = $query->getMetaData('account') ?: $GLOBALS['user'];
  $allowed = drop_dashboard_bulletin_allowed_projects($account);
  foreach ($query->getTables() as $alias => $table) {
    if ($table['table'] !== 'node') {
      continue;
    }
    if (!drop_dashboard_bulletin_view_access($account)) {
      $query->where('1 = 0');
      return;
    }
    if (isset($allowed)) {
      $query->condition(drop_dashboard_bulletin_audience_condition($alias, $allowed));
    }
  }
}

/**
 * Implements hook_query_node_access_alter().
 *
 * Protects bulletins in ordinary node lists, feeds, and site-built Views too.
 */
function drop_dashboard_query_node_access_alter(QueryAlterableInterface $query) {
  // The bulletin-specific lists already use a narrower condition.
  if ($query->hasTag('drop_bulletin_access')) {
    return;
  }
  $search = FALSE;
  foreach ($query->getTables() as $table) {
    $search = $search || $table['table'] === 'search_index';
  }
  $account = $query->getMetaData('account') ?: $GLOBALS['user'];
  $allowed = drop_dashboard_bulletin_allowed_projects($account);
  foreach ($query->getTables() as $alias => $table) {
    if ($table['table'] !== 'node') {
      continue;
    }
    $other = db_or()->condition("$alias.type", 'drop_bulletin', '<>');
    if (!empty($table['join type']) && strtoupper($table['join type']) === 'LEFT OUTER') {
      $other->isNull("$alias.nid");
    }
    if ($search || !drop_dashboard_bulletin_view_access($account)) {
      $query->condition($other);
    }
    elseif (isset($allowed)) {
      $query->condition($other->condition(drop_dashboard_bulletin_audience_condition($alias, $allowed)));
    }
  }
}

/**
 * Keeps bulletin content out of core search's index.
 */
function drop_dashboard_bulletin_exclude_search() {
  if (module_exists('search')) {
    $config = config('search.settings');
    $types = $config->get('node_types') ?: array_keys(node_type_get_names());
    $types = array_values(array_diff($types, array('drop_bulletin')));
    // Core interprets an empty array as every content type.
    $config->set('node_types', $types ?: array('_no_searchable_types'))->save();
  }
}

/**
 * Implements hook_modules_enabled().
 */
function drop_dashboard_modules_enabled($modules) {
  if (in_array('search', $modules, TRUE)) {
    drop_dashboard_bulletin_exclude_search();
  }
}

/**
 * Implements hook_form_FORM_ID_alter() for node_delete_confirm.
 *
 * After deleting a bulletin, land on the bulletin history instead of the
 * front page.
 */
function drop_dashboard_form_node_delete_confirm_alter(&$form, &$form_state) {
  if (isset($form['#node']->type) && $form['#node']->type === 'drop_bulletin') {
    $form['#submit'][] = 'drop_dashboard_bulletin_delete_submit';
  }
}

/**
 * Submit handler: where people land after deleting a bulletin.
 *
 * A destination in the query string still wins (Backdrop's form redirect).
 */
function drop_dashboard_bulletin_delete_submit($form, &$form_state) {
  global $user;
  $form_state['redirect'] = drop_dashboard_bulletin_view_access($user) ? 'drop/bulletins' : 'drop';
}

/**
 * Submit handler: emails the bulletin, as it is in the form, to its author.
 *
 * Builds the bulletin from the form without saving it, the way Preview does,
 * and sends it only to the person editing it. The form stays as it was.
 */
function drop_dashboard_bulletin_test_email_submit($form, &$form_state) {
  global $user;
  $node = node_form_submit_build_node($form, $form_state);
  if (empty($node->created)) {
    $node->created = REQUEST_TIME;
  }
  // An unsaved bulletin has no page yet: link to the bulletin history.
  $link = !empty($node->nid)
    ? url('node/' . $node->nid, array('absolute' => TRUE))
    : url('drop/bulletins', array('absolute' => TRUE));
  $result = backdrop_mail('drop_dashboard', 'bulletin', $user->mail, user_preferred_language($user), array(
    'node' => $node,
    'link' => $link,
    'test' => TRUE,
  ));
  if (!empty($result['result'])) {
    backdrop_set_message(t('A test of this bulletin was emailed to %mail only. Nothing has been saved or sent to anyone else.', array('%mail' => $user->mail)));
  }
  else {
    backdrop_set_message(t('The test email could not be sent. The site log may say why.'), 'error');
  }
  $form_state['rebuild'] = TRUE;
}

/**
 * Implements hook_form_FORM_ID_alter().
 */
function drop_dashboard_form_search_admin_settings_alter(&$form, &$form_state) {
  if (isset($form['node_settings']['node_types']['#options']['drop_bulletin'])) {
    unset($form['node_settings']['node_types']['#options']['drop_bulletin']);
  }
}

/**
 * Implements hook_form_FORM_ID_alter().
 */
function drop_dashboard_form_drop_bulletin_node_form_alter(&$form, &$form_state) {
  global $user;
  $node = $form_state['node'];
  $editing = !empty($node->nid);
  backdrop_set_title($editing ? t('Edit bulletin') : t('Add bulletin'));
  $breadcrumb = array(l(t('Home'), '<front>'), l(t('Drop Suite'), 'drop'), l(t('Bulletins'), 'drop/bulletins'));
  if ($editing) {
    $breadcrumb[] = l($node->title, 'node/' . $node->nid);
  }
  backdrop_set_breadcrumb($breadcrumb);
  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css';
  $form['actions']['#weight'] = 99;
  $form['actions']['submit']['#value'] = $editing ? t('Save') : t('Add bulletin');
  // Cancel goes back to where the person started; without a destination, to
  // the bulletin history (or the dashboard).
  if (empty($_GET['destination'])) {
    $form['actions']['cancel']['#href'] = drop_dashboard_bulletin_view_access($user) ? 'drop/bulletins' : 'drop';
    unset($form['actions']['cancel']['#options']['query'], $form['actions']['cancel']['#options']['fragment']);
  }

  // Pinned bulletins stay at the top of the dashboard block and the history.
  $form['bulletin_pinned'] = array(
    '#type' => 'checkbox',
    '#title' => t('Pin to the top'),
    '#description' => t('Keeps this bulletin first on the dashboard and in the bulletin history until it is unpinned.'),
    '#default_value' => !empty($node->sticky),
    '#access' => drop_dashboard_bulletin_add_access(),
    '#weight' => 6,
  );

  $options = drop_dashboard_bulletin_project_options($user);
  $projects = drop_dashboard_bulletin_project_ids($node);
  $form['drop_bulletin_projects']['#access'] = FALSE;
  // Preserve inaccessible audiences on edits by a member of just one team.
  if (module_implements('drop_bulletin_projects') && !array_diff($projects, array_keys($options))) {
    $form['bulletin_audience_type'] = array(
      '#type' => 'radios',
      '#title' => t('Audience'),
      '#attributes' => array('class' => array('drop-inline-options')),
      '#options' => array('everyone' => t('Everyone'), 'projects' => t('Project teams')),
      '#default_value' => $projects ? 'projects' : 'everyone',
      '#access' => (bool) $options,
      '#weight' => 5,
    );
    $form['bulletin_audience'] = array(
      '#type' => 'select',
      '#title' => t('Project teams'),
      '#multiple' => TRUE,
      '#options' => $options,
      '#default_value' => $projects,
      '#access' => (bool) $options,
      '#states' => array('visible' => array(
        ':input[name="bulletin_audience_type"]' => array('value' => 'projects'),
      )),
      '#weight' => 5.1,
    );
  }

  $publication = !empty($node->nid) ? db_select('drop_bulletin_publication', 'p')
    ->fields('p', array('published', 'send_email', 'send_slack'))
    ->condition('nid', $node->nid)
    ->execute()->fetchAssoc() : array();
  $published = !empty($publication['published']) || (!empty($node->nid) && $node->status);
  $delivery = ($node->bulletin_delivery ?? array()) + ($publication ?: array());
  $email = !$published && drop_dashboard_bulletin_email_enabled();
  $slack = !$published && in_array(TRUE, module_invoke_all('drop_bulletin_slack_available'), TRUE);
  if ($email || $slack) {
    $form['bulletin_delivery'] = array(
      '#type' => 'fieldset',
      '#title' => t('Notify on publish'),
      '#description' => t('Notifications go to eligible recipients the first time this bulletin is published. Slack recipients need a linked account.'),
      '#attributes' => array('class' => array('drop-bulletin-delivery')),
      '#weight' => 6,
    );
    if (!$slack) {
      $form['bulletin_delivery']['#description'] = t('Email goes to eligible recipients the first time this bulletin is published.');
    }
  }
  // Send a test to me: the bulletin as it is now, emailed only to the person
  // editing it, so they can check it (images, layout) before everyone gets
  // it. It saves and publishes nothing, and works after publishing too.
  if (drop_dashboard_bulletin_email_enabled() && valid_email_address((string) $user->mail)) {
    $form['actions']['bulletin_test_email'] = array(
      '#type' => 'submit',
      '#value' => t('Send a test to me'),
      '#attributes' => array(
        'class' => array('button-secondary'),
        'title' => t('Emails this bulletin, as it is now, only to @mail. Nothing is saved or published.', array('@mail' => $user->mail)),
      ),
      '#submit' => array('drop_dashboard_bulletin_test_email_submit'),
      '#weight' => 7,
    );
    if ($email) {
      $form['bulletin_delivery']['#description'] .= ' ' . t('To see the email first, use <em>Send a test to me</em>: it goes only to you.');
    }
  }
  if ($email) {
    $form['bulletin_delivery']['bulletin_send_email'] = array(
      '#type' => 'checkbox',
      '#title' => t('Send by email'),
      '#default_value' => !empty($delivery['send_email']),
      '#weight' => 6,
    );
  }
  if ($slack) {
    $form['bulletin_delivery']['bulletin_send_slack'] = array(
      '#type' => 'checkbox',
      '#title' => t('Send Slack direct messages'),
      '#default_value' => !empty($delivery['send_slack']),
      '#weight' => 7,
    );
  }
}

/**
 * Implements hook_node_validate().
 */
function drop_dashboard_node_validate($node, $form, &$form_state) {
  if ($node->type === 'drop_bulletin' && !empty($form['bulletin_audience']['#access']) &&
    $form_state['values']['bulletin_audience_type'] === 'projects' && empty($form_state['values']['bulletin_audience'])) {
    form_set_error('bulletin_audience', t('Choose at least one project team.'));
  }
}

/**
 * Implements hook_node_submit().
 */
function drop_dashboard_node_submit($node, $form, &$form_state) {
  if ($node->type !== 'drop_bulletin') {
    return;
  }
  if (!empty($form['bulletin_audience']['#access'])) {
    $node->drop_bulletin_projects[LANGUAGE_NONE] = array();
    if ($form_state['values']['bulletin_audience_type'] === 'projects') {
      foreach ($form_state['values']['bulletin_audience'] as $pid) {
        $node->drop_bulletin_projects[LANGUAGE_NONE][] = array('target_id' => (int) $pid);
      }
    }
  }
  if (isset($form_state['values']['bulletin_pinned']) && !empty($form['bulletin_pinned']['#access'])) {
    $node->sticky = (int) !empty($form_state['values']['bulletin_pinned']);
  }
  foreach (array('email', 'slack') as $channel) {
    if (isset($form['bulletin_delivery']['bulletin_send_' . $channel])) {
      $node->bulletin_delivery['send_' . $channel] = (int) !empty($form_state['values']['bulletin_send_' . $channel]);
    }
  }
  $node->comment = 0;
}

/**
 * Implements hook_node_presave().
 */
function drop_dashboard_node_presave($node) {
  if ($node->type === 'drop_bulletin') {
    $node->comment = 0;
    $node->promote = 0;
  }
}

/**
 * Implements hook_block_info().
 */
function drop_dashboard_block_info() {
  return array(
    'bulletins' => array(
      'info' => t('Bulletins'),
      'description' => t('Recent bulletins for the current viewer.'),
    ),
  );
}

/**
 * Implements hook_block_configure().
 */
function drop_dashboard_block_configure($delta = '', $settings = array()) {
  return $delta === 'bulletins' ? array(
    'limit' => array(
      '#type' => 'number',
      '#title' => t('Bulletins to show'),
      '#min' => 1,
      '#max' => 50,
      '#default_value' => $settings['limit'] ?? 5,
    ),
  ) : array();
}

/**
 * Implements hook_block_view().
 */
function drop_dashboard_block_view($delta = '', $settings = array()) {
  if ($delta !== 'bulletins' || !drop_dashboard_bulletin_view_access()) {
    return array();
  }
  $limit = max(1, min(50, (int) ($settings['limit'] ?? 5)));
  $nids = db_select('node', 'n')
    ->fields('n', array('nid'))
    ->condition('n.type', 'drop_bulletin')
    ->condition('n.status', NODE_PUBLISHED)
    ->addTag('node_access')
    ->addTag('drop_bulletin_access')
    ->orderBy('n.sticky', 'DESC')
    ->orderBy('n.created', 'DESC')
    ->orderBy('n.nid', 'DESC')
    ->range(0, $limit + 1)
    ->execute()->fetchCol();

  $content = array();
  foreach (node_load_multiple(array_slice($nids, 0, $limit)) as $node) {
    $content[$node->nid] = drop_dashboard_bulletin_card($node);
  }
  if (count($nids) > $limit) {
    $content['more'] = array('#markup' => l(t('See all bulletins'), 'drop/bulletins'));
  }
  return $content ? array('subject' => t('Bulletins'), 'content' => $content) : array();
}

/**
 * Renders the expanding card shared by the dashboard and history.
 */
function drop_dashboard_bulletin_card($node) {
  global $user;
  if (!$node->status || !drop_dashboard_bulletin_view_access($user) || !drop_dashboard_bulletin_audience_access($node, $user) || !node_access('view', $node, $user)) {
    return array();
  }

  $author = user_load($node->uid);
  $body = field_get_items('node', $node, 'body');
  $build = array(
    '#prefix' => '<article class="drop-bulletin">',
    '#suffix' => '</article>',
    '#attached' => array('css' => array(backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css')),
    'header' => array(
      '#prefix' => '<div class="drop-bulletin-header">',
      '#suffix' => '</div>',
      'heading' => array('#markup' => '<h3>' . l($node->title, 'node/' . $node->nid) . '</h3>'),
      'meta' => array('#markup' => '<span class="drop-bulletin-meta">'
        . check_plain($author ? user_format_name($author) : t('Unknown author')) . ' · '
        . check_plain(format_date($node->created, 'medium')) . '</span>'),
      'audience' => drop_dashboard_bulletin_badges($node, $user),
    ),
  );
  if ($body) {
    $item = reset($body);
    $text = _drop_dashboard_bulletin_plain_text($item['value'], $item['format']);
    $summary = !empty($item['summary']) ? _drop_dashboard_bulletin_plain_text($item['summary'], $item['format']) : $text;
    $preview = truncate_utf8($summary, 240, TRUE, TRUE);
    // Replace repeated introductions with the formatted body on expansion.
    // Keep a separately written synopsis visible above the full text.
    $repeated = $summary === '' || strpos($text, $summary) === 0;
    $class = $repeated ? ' drop-bulletin-repeat' : '';
    $build['body'] = array(
      '#prefix' => '<details class="drop-bulletin-text' . $class . '"><summary>'
        . '<span class="drop-bulletin-preview">' . check_plain($preview) . '</span>'
        . '<span class="drop-bulletin-toggle"><span>' . t('Read more') . '</span><span>' . t('Show less') . '</span></span>'
        . '</summary>',
      '#suffix' => '</details>',
      'content' => field_view_field('node', $node, 'body', array('type' => 'text_default', 'label' => 'hidden')),
    );
  }
  $build['reactions'] = drop_dashboard_bulletin_reaction_bar($node);
  return $build;
}

/**
 * Flattens filtered text for a compact preview, preserving word boundaries.
 */
function _drop_dashboard_bulletin_plain_text($value, $format) {
  $html = check_markup($value, $format);
  $html = preg_replace('~</(?:p|div|li|h[1-6])>|<br\s*/?>~i', ' ', $html);
  return trim(preg_replace('/\s+/u', ' ', decode_entities(strip_tags($html))));
}

/**
 * Renders the currently visible audience names.
 */
function drop_dashboard_bulletin_badges($node, $account) {
  $projects = drop_dashboard_bulletin_project_ids($node);
  if (!$projects || !module_implements('drop_bulletin_projects')) {
    $labels = array(t('Everyone'));
  }
  else {
    $labels = array_intersect_key(drop_dashboard_bulletin_project_options($account), array_flip($projects));
    if (!$labels) {
      $labels = array(t('Project audience'));
    }
  }
  $markup = '';
  if (!empty($node->sticky)) {
    $markup .= '<span class="drop-bulletin-badge drop-bulletin-pinned">' . t('Pinned') . '</span>';
  }
  foreach ($labels as $label) {
    $markup .= '<span class="drop-bulletin-badge">' . check_plain($label) . '</span>';
  }
  return array('#markup' => '<div class="drop-bulletin-audience">' . $markup . '</div>');
}

/**
 * Implements hook_entity_info_alter().
 */
function drop_dashboard_entity_info_alter(&$info) {
  $info['node']['view modes']['drop_bulletin_card'] = array(
    'label' => t('Bulletin card'),
    'custom settings' => FALSE,
  );
}

/**
 * Implements hook_node_view_alter().
 */
function drop_dashboard_node_view_alter(&$build) {
  $node = $build['#node'];
  if ($node->type !== 'drop_bulletin') {
    return;
  }
  if ($build['#view_mode'] === 'drop_bulletin_card') {
    $build = drop_dashboard_bulletin_card($node);
  }
  elseif ($build['#view_mode'] === 'full' && !empty($node->nid)) {
    $build['bulletin_audience'] = drop_dashboard_bulletin_badges($node, $GLOBALS['user']);
    $build['bulletin_audience']['#weight'] = -10;
    $build['bulletin_reactions'] = drop_dashboard_bulletin_reaction_bar($node);
    $build['bulletin_reactions']['#weight'] = 20;
    $build['#attached']['css'][] = backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css';
  }
}

/**
 * Implements hook_views_query_alter().
 */
function drop_dashboard_views_query_alter(&$view, &$query) {
  if ($view->name !== 'drop_bulletins' || $view->base_table !== 'node') {
    return;
  }
  $query->add_tag('drop_bulletin_access');
  $input = $view->get_exposed_input();
  if (!empty($input['bulletin_project']) && is_scalar($input['bulletin_project'])) {
    $projects = drop_dashboard_bulletin_project_options($GLOBALS['user']);
    $pid = (int) $input['bulletin_project'];
    if (isset($projects[$pid])) {
      $condition = drop_dashboard_bulletin_project_query('node');
      $condition->condition('a.drop_bulletin_projects_target_id', $pid);
      $query->add_where(0, db_and()->exists($condition));
    }
  }
}

/**
 * Implements hook_form_FORM_ID_alter().
 */
function drop_dashboard_form_views_exposed_form_alter(&$form, &$form_state) {
  if ($form_state['view']->name !== 'drop_bulletins') {
    return;
  }
  $form['#attributes']['class'][] = 'drop-bulletin-filters';
  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_dashboard') . '/drop_dashboard.css';
  if (isset($form['title'])) {
    $form['title']['#size'] = 24;
    $form['title']['#attributes']['placeholder'] = t('Search titles');
  }
  $options = drop_dashboard_bulletin_project_options($GLOBALS['user']);
  if ($options) {
    $input = $form_state['view']->get_exposed_input();
    $form['bulletin_project'] = array(
      '#type' => 'select',
      '#options' => array('' => t('— All projects —')) + $options,
      '#attributes' => array('onchange' => 'this.form.submit()'),
      '#default_value' => isset($input['bulletin_project']) && is_scalar($input['bulletin_project']) ? (int) $input['bulletin_project'] : '',
    );
    $form['#info']['filter-bulletin_project'] = array(
      'value' => 'bulletin_project',
      'label' => t('Project'),
    );
  }
}

/**
 * Implements hook_menu_alter().
 */
function drop_dashboard_menu_alter(&$items) {
  if (($items['drop/bulletins']['page arguments'][0] ?? NULL) === 'drop_bulletins') {
    $items['drop/bulletins']['access callback'] = 'drop_dashboard_bulletin_view_access';
    $items['drop/bulletins']['access arguments'] = array();
  }
}

/**
 * Implements hook_drop_quick_add_links().
 */
function drop_dashboard_drop_quick_add_links() {
  return array(array(
    'title' => t('Bulletin'),
    'path' => 'drop/bulletins/add',
    'icon' => 'megaphone',
  ));
}

/**
 * Implements hook_drop_settings_info().
 */
function drop_dashboard_drop_settings_info() {
  return array('bulletins' => array(
    'title' => t('Bulletins'),
    'description' => t('Configure bulletin email delivery.'),
    'path' => 'drop/bulletins/settings',
    'permission' => 'administer site configuration',
  ));
}

/**
 * Configures bulletin email using the site's configured mail system.
 */
function drop_dashboard_bulletin_settings($form, &$form_state) {
  $form['#config'] = 'drop_dashboard.bulletins';
  $form['email'] = array(
    '#type' => 'fieldset',
    '#title' => t('Email delivery'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['email']['email_enabled'] = array(
    '#type' => 'checkbox',
    '#title' => t('Offer email delivery when posting bulletins'),
    '#description' => t('Enable this after configuring outgoing mail for the site.'),
    '#default_value' => config_get('drop_dashboard.bulletins', 'email_enabled'),
  );
  $form['email']['email_format'] = array(
    '#type' => 'radios',
    '#title' => t('Email format'),
    '#options' => array(
      'html' => t('HTML: the bulletin text, author and a link'),
      'plain' => t('Plain text: a short note with a link'),
    ),
    '#description' => t('HTML needs a mail system that sends HTML (Mime Mail or SendGrid). With the core mail system the HTML is converted to plain text automatically.'),
    '#default_value' => drop_dashboard_bulletin_email_format(),
  );
  $form = system_settings_form($form);
  $form['actions']['#weight'] = 99;
  return $form;
}

/**
 * Returns the configured bulletin email format, HTML unless set to plain.
 */
function drop_dashboard_bulletin_email_format() {
  return config_get('drop_dashboard.bulletins', 'email_format') === 'plain' ? 'plain' : 'html';
}

/**
 * Checks whether the site has enabled Bulletin email.
 */
function drop_dashboard_bulletin_email_enabled() {
  return config_get('drop_dashboard.bulletins', 'email_enabled') &&
    valid_email_address((string) config_get('system.core', 'site_mail'));
}

/**
 * Implements hook_node_insert().
 */
function drop_dashboard_node_insert($node) {
  if ($node->type === 'drop_bulletin') {
    db_insert('drop_bulletin_publication')->fields(array('nid' => $node->nid))->execute();
    drop_dashboard_bulletin_publish($node);
  }
}

/**
 * Implements hook_node_update().
 */
function drop_dashboard_node_update($node) {
  if ($node->type === 'drop_bulletin' && $node->isActiveRevision()) {
    drop_dashboard_bulletin_publish($node);
  }
}

/**
 * Records delivery choices on drafts and dispatches the first publication.
 */
function drop_dashboard_bulletin_publish($node) {
  if (!empty($node->bulletin_delivery)) {
    db_update('drop_bulletin_publication')
      ->fields($node->bulletin_delivery)
      ->condition('nid', $node->nid)
      ->condition('published', 0)
      ->execute();
    unset($node->bulletin_delivery);
  }
  if (!$node->status || !db_update('drop_bulletin_publication')
    ->fields(array('published' => 1))
    ->condition('nid', $node->nid)
    ->condition('published', 0)
    ->execute()) {
    return;
  }

  $delivery = db_select('drop_bulletin_publication', 'p')
    ->fields('p', array('send_email', 'send_slack'))
    ->condition('nid', $node->nid)
    ->execute()->fetchAssoc();
  if ($delivery['send_email'] && drop_dashboard_bulletin_email_enabled()) {
    drop_dashboard_bulletin_queue($node, 'email');
  }
  $node->bulletin_send_slack = (bool) $delivery['send_slack'];
  module_invoke_all('drop_bulletin_publish', $node);
  unset($node->bulletin_send_slack);
}

/**
 * Enqueues a delivery channel with the audience at first publication.
 */
function drop_dashboard_bulletin_queue($node, $channel) {
  $projects = module_implements('drop_bulletin_projects') ? drop_dashboard_bulletin_project_ids($node) : array();
  $last_uid = db_select('users', 'u')->fields('u', array('uid'))->orderBy('uid', 'DESC')
    ->range(0, 1)->execute()->fetchField();
  $item = array(
    'nid' => $node->nid,
    'channel' => $channel,
    'projects' => $projects,
    'cursor' => 0,
    'last_uid' => (int) $last_uid,
  );
  if (!BackdropQueue::get('drop_bulletin_expand', TRUE)->createItem($item)) {
    throw new RuntimeException('Could not queue bulletin delivery.');
  }
}

/**
 * Implements hook_cron_queue_info().
 */
function drop_dashboard_cron_queue_info() {
  return array(
    'drop_bulletin_expand' => array('worker callback' => 'drop_dashboard_bulletin_expand', 'time' => 10),
    'drop_bulletin_delivery' => array('worker callback' => 'drop_dashboard_bulletin_deliver', 'time' => 30),
  );
}

/**
 * Splits a publication into one delivery item per eligible recipient.
 */
function drop_dashboard_bulletin_expand($item) {
  $node = node_load($item['nid']);
  if (!$node || !$node->status || $node->type !== 'drop_bulletin') {
    return;
  }
  $uids = db_select('users', 'u')->fields('u', array('uid'))
    ->condition('u.status', 1)
    ->condition('u.uid', $item['cursor'], '>')
    ->condition('u.uid', $item['last_uid'], '<=')
    ->orderBy('u.uid')
    ->range(0, 100)
    ->execute()->fetchCol();
  if (!$uids) {
    return;
  }

  $transaction = db_transaction();
  try {
    $queue = BackdropQueue::get('drop_bulletin_delivery', TRUE);
    foreach (user_load_multiple($uids) as $account) {
      if (drop_dashboard_bulletin_recipient_access($node, $account, $item['projects'])) {
        $delivery = array('uid' => $account->uid) + $item;
        if (!$queue->createItem($delivery)) {
          throw new RuntimeException('Could not queue a bulletin recipient.');
        }
      }
    }
    $item['cursor'] = end($uids);
    if (count($uids) === 100 && $item['cursor'] < $item['last_uid'] &&
      !BackdropQueue::get('drop_bulletin_expand', TRUE)->createItem($item)) {
      throw new RuntimeException('Could not queue the next group of bulletin recipients.');
    }
  }
  catch (Exception $exception) {
    $transaction->rollback();
    throw $exception;
  }
}

/**
 * Checks the original and current audiences before sending.
 */
function drop_dashboard_bulletin_recipient_access($node, $account, array $original_audience) {
  if (!$account->status || !drop_dashboard_bulletin_view_access($account) ||
    !drop_dashboard_bulletin_audience_access($node, $account) || !node_access('view', $node, $account)) {
    return FALSE;
  }
  if ($original_audience && !module_implements('drop_bulletin_projects')) {
    return FALSE;
  }
  $allowed = drop_dashboard_bulletin_allowed_projects($account);
  return !$original_audience || !isset($allowed) || (bool) array_intersect($original_audience, $allowed);
}

/**
 * Sends a delivery item if its recipient still has access.
 */
function drop_dashboard_bulletin_deliver($item) {
  $node = node_load($item['nid']);
  $account = user_load($item['uid']);
  if (!$node || $node->type !== 'drop_bulletin' || !$node->status || !$account ||
    !drop_dashboard_bulletin_recipient_access($node, $account, $item['projects'])) {
    return;
  }

  $link = url('node/' . $node->nid, array('absolute' => TRUE));
  if ($item['channel'] === 'email' && drop_dashboard_bulletin_email_enabled() && valid_email_address($account->mail)) {
    $language = user_preferred_language($account);
    $result = backdrop_mail('drop_dashboard', 'bulletin', $account->mail, $language, array('node' => $node, 'link' => $link));
    if (empty($result['result'])) {
      watchdog('drop_dashboard', 'Bulletin @nid email delivery failed for user @uid.', array('@nid' => $node->nid, '@uid' => $account->uid), WATCHDOG_WARNING);
    }
  }
  elseif ($item['channel'] === 'slack') {
    module_invoke_all('drop_bulletin_deliver_slack', $node, $account, $link);
  }
}

/**
 * Implements hook_mail().
 */
function drop_dashboard_mail($key, &$message, $params) {
  if ($key !== 'bulletin') {
    return;
  }
  $node = $params['node'];
  $options = array('langcode' => $message['language']->langcode);
  $title = trim(preg_replace('/[\r\n]+/', ' ', $node->title));
  $message['subject'] = t('New bulletin: !title', array('!title' => $title), $options);
  // A test from the bulletin form says so, at the top and in the subject.
  $test = !empty($params['test']);
  if ($test) {
    $message['subject'] = t('[Test] !subject', array('!subject' => $message['subject']), $options);
    $test_note = t('This is a test of the bulletin email. Only you received it; nothing has been sent to anyone else.', array(), $options);
  }
  if (drop_dashboard_bulletin_email_format() === 'plain') {
    if ($test) {
      $message['body'][] = $test_note;
    }
    $message['body'][] = t('Read the bulletin: !url', array('!url' => $params['link']), $options);
    return;
  }
  $html = drop_dashboard_bulletin_email_html($node, $params['link'], $options);
  if ($test) {
    $html = '<p style="margin:0 0 16px;padding:8px 12px;background:#fff8e1;border:1px solid #f0c36d;border-radius:4px;font-family:Arial,Helvetica,sans-serif;font-size:14px;color:#5d4200;">' . check_plain($test_note) . '</p>' . $html;
  }
  $message['body'][] = $html;
  // Core's mail system flattens HTML to plain text and expects a plain
  // Content-Type; any other mail system is told to send HTML.
  if (get_class(backdrop_mail_system('drop_dashboard', 'bulletin')) !== 'DefaultMailSystem') {
    $message['headers']['Content-Type'] = 'text/html; charset=UTF-8';
  }
}

/**
 * Keeps images in a bulletin email from running off a phone's screen.
 *
 * Mail clients ignore stylesheets, so each image gets an inline
 * max-width:100% and height:auto. Outlook on Windows ignores max-width and
 * uses the width attribute, so a width over 600 pixels (the email's column)
 * is capped at 600, and the height attribute is dropped to keep the shape.
 *
 * @param string $html
 *   The bulletin body HTML.
 *
 * @return string
 *   The HTML with every image made to fit.
 */
function drop_dashboard_bulletin_email_fit_images($html) {
  return preg_replace_callback('~<img\b[^>]*>~i', function ($match) {
    $tag = $match[0];
    if (preg_match('~\swidth\s*=\s*"?(\d+)~i', $tag, $width) && (int) $width[1] > 600) {
      $tag = preg_replace('~\swidth\s*=\s*"?\d+[^"\s>]*"?~i', ' width="600"', $tag);
      $tag = preg_replace('~\sheight\s*=\s*"?\d+[^"\s>]*"?~i', '', $tag);
    }
    $fit = 'max-width:100%;height:auto;';
    if (preg_match('~\sstyle\s*=\s*"~i', $tag)) {
      return preg_replace('~(\sstyle\s*=\s*")~i', '$1' . $fit, $tag, 1);
    }
    return preg_replace('~^<img\b~i', '<img style="' . $fit . '"', $tag);
  }, $html);
}

/**
 * Builds the HTML body of a bulletin email.
 *
 * @param object $node
 *   The bulletin node.
 * @param string $link
 *   The absolute URL of the bulletin.
 * @param array $options
 *   Options for t(), including the langcode.
 *
 * @return string
 *   HTML with inline styles, since mail clients ignore stylesheets.
 */
function drop_dashboard_bulletin_email_html($node, $link, array $options) {
  $author = user_load($node->uid);
  $meta = check_plain($author ? user_format_name($author) : t('Unknown author', array(), $options))
    . ' · ' . check_plain(format_date($node->created, 'medium'));
  $text = '';
  $body = field_get_items('node', $node, 'body');
  if ($body) {
    $item = reset($body);
    $text = check_markup($item['value'], $item['format']);
    // Mail clients cannot follow relative links or images.
    $text = preg_replace('~(href|src)="/(?!/)~i', '$1="' . $GLOBALS['base_url'] . '/', $text);
    $text = drop_dashboard_bulletin_email_fit_images($text);
  }
  $pinned = !empty($node->sticky) ? ' · ' . t('Pinned', array(), $options) : '';
  $html = '<div style="font-family:Arial,Helvetica,sans-serif;font-size:16px;line-height:1.5;color:#222;max-width:640px;">';
  $html .= '<h2 style="margin:0 0 4px;font-size:22px;">' . check_plain($node->title) . '</h2>';
  $html .= '<p style="margin:0 0 16px;color:#666;font-size:14px;">' . $meta . check_plain($pinned) . '</p>';
  $html .= $text;
  $html .= '<p style="margin:24px 0 0;"><a href="' . check_url($link) . '" style="display:inline-block;padding:10px 18px;background:#1a5fb4;color:#fff;text-decoration:none;border-radius:4px;">'
    . t('Read on the site', array(), $options) . '</a></p>';
  $html .= '</div>';
  return $html;
}

/**
 * Implements hook_node_delete().
 */
function drop_dashboard_node_delete($node) {
  if ($node->type === 'drop_bulletin') {
    db_delete('drop_bulletin_publication')->condition('nid', $node->nid)->execute();
    db_delete('drop_bulletin_reaction')->condition('nid', $node->nid)->execute();
  }
}

/**
 * Implements hook_user_delete().
 */
function drop_dashboard_user_delete($account) {
  db_delete('drop_bulletin_reaction')->condition('uid', $account->uid)->execute();
}

/**
 * Checks access to a bulletin's reaction endpoint.
 */
function drop_dashboard_bulletin_reaction_access($node) {
  global $user;
  return $user->uid && $node->type === 'drop_bulletin' && $node->status &&
    drop_dashboard_bulletin_view_access($user) && drop_dashboard_bulletin_audience_access($node, $user) && node_access('view', $node);
}

/**
 * Loads the reactions for a bulletin.
 */
function drop_dashboard_bulletin_reactions($nid) {
  $rows = db_select('drop_bulletin_reaction', 'r')->fields('r', array('emoji', 'uid'))
    ->condition('nid', $nid)->execute();
  $reactions = array_fill_keys(array_keys(drop_suite_reaction_emojis()), array());
  foreach ($rows as $row) {
    $reactions[$row->emoji][] = (int) $row->uid;
  }
  return $reactions;
}

/**
 * Builds the shared reaction bar with a session-bound POST token.
 */
function drop_dashboard_bulletin_reaction_bar($node) {
  if (!drop_dashboard_bulletin_reaction_access($node)) {
    return array();
  }
  $reactions = drop_dashboard_bulletin_reactions($node->nid);
  $uids = array_unique(array_merge(...array_values($reactions)));
  $path = 'drop/bulletins/react/' . $node->nid;
  return array(
    '#markup' => drop_suite_render_reactions($reactions, $uids ? user_load_multiple($uids) : array(), array(
      'react_url' => url($path, array('query' => array('token' => backdrop_get_token($path)))),
      'labels' => array(
        'thumbsup' => t('Thumbs up'),
        'heart' => t('Heart'),
        'tada' => t('Celebrate'),
        'eyes' => t('Eyes'),
      ),
    )),
    '#prefix' => '<div class="drop-bulletin-reactions">',
    '#suffix' => '</div>',
    '#attached' => drop_suite_reactions_attached(),
  );
}

/**
 * Toggles a bulletin reaction and returns the shared AJAX response.
 */
function drop_dashboard_bulletin_react($node) {
  global $user;
  $path = 'drop/bulletins/react/' . $node->nid;
  if ($_SERVER['REQUEST_METHOD'] !== 'POST' || empty($_GET['token']) || !is_string($_GET['token']) ||
    !backdrop_valid_token($_GET['token'], $path) || empty($_POST['emoji']) || !is_string($_POST['emoji']) ||
    !isset(drop_suite_reaction_emojis()[$_POST['emoji']])) {
    return MENU_ACCESS_DENIED;
  }
  $emoji = $_POST['emoji'];
  $key = 'drop_bulletin_react:' . $node->nid . ':' . $user->uid . ':' . $emoji;
  if (!lock_acquire($key)) {
    backdrop_add_http_header('Status', '409 Conflict');
    backdrop_json_output(array());
    backdrop_exit();
  }
  try {
    $fields = array('nid' => $node->nid, 'uid' => $user->uid, 'emoji' => $emoji);
    if (!db_delete('drop_bulletin_reaction')->condition('nid', $node->nid)
      ->condition('uid', $user->uid)->condition('emoji', $emoji)->execute()) {
      db_insert('drop_bulletin_reaction')->fields($fields)->execute();
    }
  }
  finally {
    lock_release($key);
  }
  backdrop_json_output(array(
    'reactions' => drop_suite_format_reactions_response(drop_dashboard_bulletin_reactions($node->nid), $user->uid),
  ));
  backdrop_exit();
}
