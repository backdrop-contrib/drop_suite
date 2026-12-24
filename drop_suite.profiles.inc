<?php
/**
 * @file
 * Colleague profiles: page, form, Directory columns and fields.
 *
 * Used when the setting drop_suite.settings:profiles is on. The access rules
 * and the hooks are in drop_suite.module.
 */

/**
 * Page callback: a colleague's profile.
 *
 * @param object $account
 *   The colleague.
 *
 * @return array
 *   Render array.
 */
function drop_suite_profile_page($account) {
  global $user;
  $own = $account->uid == $user->uid;
  $name = user_format_name($account);

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(t('Directory'), 'drop/directory'),
  ));

  $build = array(
    '#attached' => array(
      'css' => array(
        backdrop_get_path('module', 'drop_suite') . '/drop_suite.css',
        backdrop_get_path('module', 'drop_suite') . '/drop_suite.profiles.css',
      ),
    ),
  );

  $actions = array();
  if (drop_suite_profile_edit_access($account)) {
    $actions[] = l($own ? t('Edit my profile') : t('Edit profile'), 'drop/directory/' . $account->uid . '/edit');
  }
  if (module_exists('drop_tickets') && user_access('access drop_tickets')) {
    $actions[] = l(t('Tickets'), 'drop/tickets/member/' . $account->uid);
  }
  $build['actions'] = array(
    '#markup' => drop_suite_page_actions($actions),
    '#weight' => -20,
  );

  // The Field API part, in the order set on Manage display.
  field_attach_prepare_view('user', array($account->uid => $account), 'drop_profile');
  $content = field_attach_view('user', $account, 'drop_profile');
  // The photo sits beside the rest, with the name as its text alternative.
  unset($content['field_profile_photo']);
  $has_fields = (bool) element_children($content);

  $build['profile'] = array(
    '#type' => 'container',
    '#attributes' => array('class' => array('drop-profile')),
  );
  $build['profile']['photo'] = array(
    '#markup' => drop_suite_profile_photo($account, 'medium'),
  );
  $build['profile']['details'] = array(
    '#type' => 'container',
    '#attributes' => array('class' => array('drop-profile-details', 'drop-meta-fields')),
  );
  $details = &$build['profile']['details'];
  if (!$has_fields) {
    $details['empty'] = array(
      '#markup' => '<p>' . ($own
        ? t('Your profile is empty. Tell your colleagues who you are.')
        : t('@name has not filled in a profile yet.', array('@name' => $name))) . '</p>',
    );
  }
  $details['fields'] = $content;

  $rows = array();
  if (drop_suite_profile_shows_email($account)) {
    $rows[] = array(t('Email'), l($account->mail, 'mailto:' . $account->mail));
  }
  $time = drop_suite_profile_local_time($account);
  if ($time !== '') {
    $rows[] = array(t('Local time'), $time);
  }
  $rows[] = array(t('Last online'), $account->access
    ? t('@time ago', array('@time' => format_interval(REQUEST_TIME - $account->access)))
    : t('Never'));
  $projects = _drop_suite_profile_project_links($account);
  if ($projects) {
    $rows[] = array(t('Projects'), implode(', ', $projects));
  }
  $html = '';
  foreach ($rows as $row) {
    $html .= '<div class="drop-meta-row"><div class="drop-meta-label">' . $row[0] . '</div><div class="drop-meta-value">' . $row[1] . '</div></div>';
  }
  $details['rows'] = array('#markup' => $html, '#weight' => 100);

  return $build;
}

/**
 * Returns links to the active projects a colleague is on the team of (Drop Teams).
 *
 * Leaves out projects the viewer can't see.
 *
 * @param object $account
 *   The colleague.
 *
 * @return array
 *   HTML links, sorted by project name.
 */
function _drop_suite_profile_project_links($account) {
  if (!module_exists('drop_teams') || !drop_teams_enabled()) {
    return array();
  }
  $pids = drop_teams_user_group_ids($account);
  $names = array();
  foreach ($pids ? entity_load('drop_project', $pids) : array() as $project) {
    if (!empty($project->active) && drop_suite_project_access('view', $project)) {
      $names[$project->pid] = $project->name;
    }
  }
  natcasesort($names);
  $links = array();
  foreach ($names as $pid => $name) {
    $links[] = l($name, 'drop/projects/' . $pid);
  }
  return $links;
}

/**
 * Form callback: edits a colleague's profile.
 *
 * @param object $account
 *   The colleague.
 */
function drop_suite_profile_form($form, &$form_state, $account) {
  global $user;
  form_load_include($form_state, 'inc', 'drop_suite', 'drop_suite.profiles');
  $own = $account->uid == $user->uid;
  $name = user_format_name($account);
  backdrop_set_title($own ? t('Edit my profile') : t('Edit profile of @name', array('@name' => $name)));
  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(t('Directory'), 'drop/directory'),
    l($name, 'drop/directory/' . $account->uid),
  ));

  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_suite') . '/drop_suite.css';
  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_suite') . '/drop_suite.profiles.css';
  $form_state['drop_suite_profile_uid'] = $account->uid;

  $form['intro'] = array(
    '#markup' => '<p>' . t('Everything here is optional. Colleagues can see what you fill in; what you leave empty is not shown.') . '</p>',
    '#weight' => -20,
  );

  // Only the profile's own fields: the account may have others.
  field_attach_form('user', $account, $form, $form_state);
  $fields = drop_suite_profile_fields();
  foreach (array_keys(field_info_instances('user', 'user')) as $field_name) {
    if (isset($form[$field_name]) && !isset($fields[$field_name])) {
      $form[$field_name]['#access'] = FALSE;
    }
  }

  $form['show_email'] = array(
    '#type' => 'checkbox',
    '#title' => t('Show my email address (@mail)', array('@mail' => $account->mail)),
    '#default_value' => drop_suite_profile_shows_email($account),
    '#weight' => 50,
  );
  // The same setting as on My settings. Asked here too, because the Directory
  // shows a wrong local time for anyone who never set it.
  $form['timezone'] = array(
    '#type' => 'select',
    '#title' => t('Time zone'),
    '#options' => system_time_zones(),
    '#default_value' => $account->timezone ? $account->timezone : config_get('system.date', 'default_timezone'),
    '#description' => t('Colleagues see your local time. This is also the time zone in My settings.'),
    '#access' => (bool) config_get('system.date', 'user_configurable_timezones'),
    '#weight' => 51,
  );

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Save'),
  );
  $form['actions']['cancel'] = drop_suite_cancel_link('drop/directory/' . $account->uid);
  return $form;
}

/**
 * Validation handler for drop_suite_profile_form().
 */
function drop_suite_profile_form_validate($form, &$form_state) {
  $account = user_load($form_state['drop_suite_profile_uid']);
  field_attach_form_validate('user', clone $account, $form, $form_state);
}

/**
 * Submit handler for drop_suite_profile_form().
 */
function drop_suite_profile_form_submit($form, &$form_state) {
  // Loaded fresh, so a change made to the account since the form was opened
  // (a new password, other settings) is not undone.
  $account = user_load($form_state['drop_suite_profile_uid'], TRUE);
  field_attach_submit('user', $account, $form, $form_state);
  if (!is_array($account->data)) {
    $account->data = array();
  }
  $account->data['drop_profile']['show_email'] = !empty($form_state['values']['show_email']);
  if (!empty($form_state['values']['timezone'])) {
    $account->timezone = $form_state['values']['timezone'];
  }
  $account->save();
  backdrop_set_message(t('Profile saved.'));
  $form_state['redirect'] = 'drop/directory/' . $account->uid;
}

/**
 * Returns a colleague's photo, or their initial when there is none.
 *
 * @param object $account
 *   The colleague.
 * @param string $image_style
 *   Image style for the photo.
 *
 * @return string
 *   HTML.
 */
function drop_suite_profile_photo($account, $image_style = 'thumbnail') {
  $name = user_format_name($account);
  $fields = drop_suite_profile_fields();
  $items = isset($fields['field_profile_photo']) ? field_get_items('user', $account, 'field_profile_photo') : FALSE;
  if ($items && !empty($items[0]['uri'])) {
    $image = theme('image_style', array(
      'style_name' => $image_style,
      'uri' => $items[0]['uri'],
      'alt' => t('Photo of @name', array('@name' => $name)),
    ));
    return '<span class="drop-profile-photo">' . $image . '</span>';
  }
  $initial = backdrop_strtoupper(backdrop_substr($name, 0, 1));
  return '<span class="drop-profile-photo drop-profile-photo--initial" aria-hidden="true">' . check_plain($initial) . '</span>';
}

/**
 * Returns the time it is now for a colleague.
 *
 * @param object $account
 *   The colleague.
 *
 * @return string
 *   For example "Tue 2:32 PM", or an empty string when the site has one time
 *   zone for everyone or the account has none.
 */
function drop_suite_profile_local_time($account) {
  if (empty($account->timezone) || !config_get('system.date', 'user_configurable_timezones')) {
    return '';
  }
  return format_date(REQUEST_TIME, 'custom', 'D g:i A', $account->timezone);
}

/**
 * Tells whether a colleague shows their account's email address.
 *
 * Hidden until they choose to show it.
 *
 * @param object $account
 *   The colleague.
 *
 * @return bool
 */
function drop_suite_profile_shows_email($account) {
  return is_array($account->data) && !empty($account->data['drop_profile']['show_email']);
}

/**
 * Returns the first value of a text field on an account, as plain text.
 */
function _drop_suite_profile_text($account, $field_name) {
  $items = field_get_items('user', $account, $field_name);
  return $items && isset($items[0]['value']) ? trim($items[0]['value']) : '';
}

/**
 * Tells whether a colleague's name or profile contains some text.
 *
 * Looks only at what the profile shows.
 *
 * @param object $account
 *   The colleague.
 * @param string $search
 *   The text to look for; upper and lower case count as the same.
 *
 * @return bool
 */
function _drop_suite_profile_matches($account, $search) {
  $texts = array(user_format_name($account));
  if (drop_suite_profile_shows_email($account)) {
    $texts[] = $account->mail;
  }
  foreach (array_keys(drop_suite_profile_fields()) as $field_name) {
    $items = field_get_items('user', $account, $field_name);
    foreach ($items ? $items : array() as $item) {
      if (isset($item['value']) && is_scalar($item['value'])) {
        $texts[] = $item['value'];
      }
    }
  }
  return strpos(backdrop_strtolower(implode("\n", $texts)), backdrop_strtolower($search)) !== FALSE;
}

/**
 * Adds photos, what people do, location, local time and search to the Directory.
 *
 * @param array $build
 *   The page's render array; its table is keyed by column and user ID.
 * @param array $accounts
 *   The accounts listed, keyed by user ID.
 */
function _drop_suite_profile_directory(array &$build, array $accounts) {
  global $user;
  $search = isset($_GET['search']) && is_string($_GET['search']) ? trim($_GET['search']) : '';
  $fields = drop_suite_profile_fields();
  $has_location = isset($fields['field_profile_location']);

  $rows = array();
  foreach ($build['table']['#rows'] as $uid => $row) {
    $account = $accounts[$uid];
    if ($search !== '' && !_drop_suite_profile_matches($account, $search)) {
      continue;
    }
    $role = isset($fields['field_profile_role']) ? _drop_suite_profile_text($account, 'field_profile_role') : '';
    $name = '<div class="drop-profile-person">' . drop_suite_profile_photo($account)
      . '<div>' . drop_suite_profile_name_link($account)
      . ($role !== '' ? '<div class="drop-profile-role">' . check_plain($role) . '</div>' : '')
      . '</div></div>';

    $added = array('name' => $name);
    if ($has_location) {
      $location = _drop_suite_profile_text($account, 'field_profile_location');
      $added['location'] = $location !== '' ? check_plain($location) : '—';
    }
    $time = drop_suite_profile_local_time($account);
    $added['local_time'] = $time !== '' ? $time : '—';
    $rows[$uid] = $added + $row;
  }

  $header = array('name' => $build['table']['#header']['name']);
  if ($has_location) {
    $header['location'] = t('Location');
  }
  $header['local_time'] = t('Local time');
  $build['table']['#header'] = $header + $build['table']['#header'];
  $build['table']['#rows'] = $rows;
  $build['table']['#empty'] = t('No colleagues match your search.');

  $form = '<form method="get" action="' . check_plain(url('drop/directory')) . '" class="drop-profile-search">';
  // Without clean URLs the path itself is in the query, which a GET form
  // would otherwise drop.
  if (!config_get('system.core', 'clean_url')) {
    $form .= '<input type="hidden" name="q" value="drop/directory">';
  }
  $form .= '<input type="search" name="search" class="form-search" value="' . check_plain($search) . '" placeholder="' . t('Name, language, skill…') . '" aria-label="' . t('Search colleagues') . '">'
    . ' <button type="submit" class="form-submit button-secondary">' . t('Search') . '</button>'
    . ($search !== '' ? ' ' . l(t('Show everyone'), 'drop/directory') : '');
  if (drop_suite_profile_access($user)) {
    $form .= '<span class="drop-profile-search__own">' . l(t('My profile'), 'drop/directory/' . $user->uid) . '</span>';
  }
  $form .= '</form>';
  $build['profile_search'] = array(
    // Built above from escaped values; #markup is not filtered.
    '#markup' => $form,
    '#weight' => -10,
  );
  $build['#attached']['css'][] = backdrop_get_path('module', 'drop_suite') . '/drop_suite.profiles.css';
}

/**
 * Creates the profile fields that are missing on the user account.
 *
 * Safe to run again: existing fields and a site's changes to them are kept.
 */
function _drop_suite_profile_ensure_fields() {
  $weight = 0;
  foreach (_drop_suite_profile_default_fields() as $field_name => $info) {
    if (!field_info_field($field_name)) {
      field_create_field(array('field_name' => $field_name) + $info['field']);
    }
    if (!field_info_instance('user', $field_name, 'user')) {
      field_create_instance(array(
        'field_name' => $field_name,
        'entity_type' => 'user',
        'bundle' => 'user',
        'label' => $info['label'],
        'description' => $info['description'],
        'required' => FALSE,
        'settings' => $info['settings'],
        'widget' => $info['widget'] + array('weight' => $weight),
        'display' => array(
          // Hidden on Backdrop's own account page, also when profiles are
          // off: only the profile page checks who may see them.
          'default' => array('type' => 'hidden', 'label' => 'hidden'),
          'drop_profile' => $info['display'] + array('label' => 'inline', 'weight' => $weight),
        ),
      ));
    }
    $weight++;
  }
}

/**
 * Returns the fields a new site starts with, keyed by field name.
 *
 * All are optional: a field left empty is not shown, so filling one in is how
 * a person chooses to share it.
 *
 * @return array
 *   Per field: field, label, description, settings, widget and display.
 */
function _drop_suite_profile_default_fields() {
  $t = get_t();
  $line = array(
    'field' => array('type' => 'text', 'cardinality' => 1, 'settings' => array('max_length' => 255)),
    'description' => '',
    'settings' => array('text_processing' => 0),
    'widget' => array('type' => 'text_textfield'),
    'display' => array('type' => 'text_default'),
  );
  $paragraph = array(
    'field' => array('type' => 'text_long', 'cardinality' => 1),
    'widget' => array('type' => 'text_textarea', 'settings' => array('rows' => 4)),
  ) + $line;

  // Photos are for colleagues only, so they belong in private storage. A site
  // without a private files directory can't store them there.
  $scheme = config_get('system.core', 'file_private_path') ? 'private' : 'public';

  $fields['field_profile_photo'] = array(
    'label' => $t('Photo'),
    'description' => '',
    'field' => array('type' => 'image', 'cardinality' => 1, 'settings' => array('uri_scheme' => $scheme)),
    'settings' => array(
      'file_directory' => 'drop_profiles',
      'file_extensions' => 'png jpg jpeg gif',
      'max_filesize' => '8 MB',
      'max_dimensions' => '1200x1200',
      'alt_field' => 0,
      'title_field' => 0,
    ),
    'widget' => array(
      'type' => 'image_image',
      'settings' => array('preview_image_style' => 'thumbnail'),
    ),
    'display' => array(
      'type' => 'image',
      'label' => 'hidden',
      'settings' => array('image_style' => 'medium', 'image_link' => ''),
    ),
  );
  $fields['field_profile_role'] = array(
    'label' => $t('What I do'),
    'description' => $t('For example: Volunteer coordinator.'),
  ) + $line;
  $fields['field_profile_intro'] = array(
    'label' => $t('About me'),
    'description' => $t('A few sentences to introduce yourself.'),
  ) + $paragraph;
  $fields['field_profile_location'] = array(
    'label' => $t('Location'),
    'description' => $t('Country or city.'),
  ) + $line;
  $fields['field_profile_languages'] = array(
    'label' => $t('Languages'),
    'description' => '',
  ) + $line;
  $fields['field_profile_skills'] = array(
    'label' => $t('Skills and interests'),
    'description' => '',
  ) + $line;
  $fields['field_profile_contact'] = array(
    'label' => $t('How to reach me'),
    'description' => $t('Phone, chat name, or the best time to call. Colleagues can see what you write here.'),
  ) + array(
    'widget' => array('type' => 'text_textarea', 'settings' => array('rows' => 2)),
  ) + $paragraph;

  return $fields;
}

/**
 * Turns colleague profiles on or off.
 *
 * The fields are created the first time, so sites that don't use profiles
 * never get them. Turning profiles off keeps the fields and their values.
 *
 * @param bool $enabled
 *   Whether profiles should be on.
 */
function _drop_suite_profiles_set($enabled) {
  $config = config('drop_suite.settings');
  if ($enabled) {
    _drop_suite_profile_ensure_fields();
    $config->set('profiles_ready', TRUE);
  }
  $config->set('profiles', $enabled);
  $config->save();
  // The profile display exists from now on.
  entity_info_cache_clear();
  field_info_cache_clear();
}
