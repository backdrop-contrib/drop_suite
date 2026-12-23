<?php
/**
 * @file
 * Admin pages for Drop Suite: project management.
 */

// ---------------------------------------------------------------------------
// Project Field UI landing page
// ---------------------------------------------------------------------------

/**
 * Page callback: Field UI landing page for the project entity.
 *
 * Field UI attaches "Manage fields" and "Manage display" tabs automatically.
 */
function drop_suite_project_manage_page() {
  $count = db_select('drop_project', 'p')
    ->countQuery()->execute()->fetchField();
  $active = db_select('drop_project', 'p')
    ->condition('active', 1)
    ->countQuery()->execute()->fetchField();

  $output = '<p>' . t('The Project entity is used across the Drop Suite for tickets, time tracking, and monitoring.') . '</p>';
  $output .= '<p>' . t('@total projects (@active active).', array(
    '@total' => $count,
    '@active' => $active,
  )) . '</p>';
  $output .= '<p>' . l(t('← Back to project list'), 'drop/projects') . '</p>';

  return $output;
}

// ---------------------------------------------------------------------------
// Project list
// ---------------------------------------------------------------------------

/**
 * Page callback: list all projects.
 */
function drop_suite_project_list() {
  backdrop_set_title(t('Projects'));

  $projects = db_select('drop_project', 'p')
    ->addTag('drop_project_access')
    ->fields('p')
    ->orderBy('p.active', 'DESC')
    ->orderBy('p.name', 'ASC')
    ->execute()
    ->fetchAll();

  if (empty($projects)) {
    return '<p>' . t('No projects yet. !link.', array(
      '!link' => l(t('Add your first project'), 'drop/projects/add'),
    )) . '</p>';
  }

  $has_crm = module_exists('drop_crm');

  $rows = array();
  foreach ($projects as $project) {
    $status = $project->active ? t('Active') : '<em>' . t('Archived') . '</em>';
    $label  = l(check_plain($project->name), 'drop/projects/' . $project->pid);

    $links = array(
      l(t('Edit'), 'drop/projects/' . $project->pid . '/edit', drop_suite_return_link_options()),
      l(t('Delete'), 'drop/projects/' . $project->pid . '/delete', drop_suite_return_link_options()),
    );

    $prefix_cell = !empty($project->prefix)
      ? '<code>' . check_plain($project->prefix) . '</code>'
      : '—';

    $row = array(
      array('data' => $label),
      array('data' => $prefix_cell),
    );

    // Contact column — only when CRM is enabled.
    if ($has_crm) {
      $contact_cell = '—';
      if (!empty($project->cid)) {
        $contacts = entity_load('crm_contact', array((int) $project->cid));
        if ($contacts) {
          $contact = reset($contacts);
          $contact_cell = l(check_plain($contact->name), 'drop/crm/contact/' . $project->cid);
        }
      }
      $row[] = array('data' => $contact_cell);
    }

    $row[] = array('data' => $status);
    $row[] = array('data' => implode(' · ', $links));
    $rows[] = $row;
  }

  $header = array(t('Project'), t('Prefix'));
  if ($has_crm) {
    $header[] = t('Contact');
  }
  $header[] = t('Status');
  $header[] = t('Actions');

  return theme('table', array(
    'header'     => $header,
    'rows'       => $rows,
    'attributes' => array('class' => array('drop-time-project-table')),
  ));
}

// ---------------------------------------------------------------------------
// Project view
// ---------------------------------------------------------------------------

/**
 * Page callback: view a single project with its ticket list.
 */
function drop_suite_project_view($project) {
  backdrop_set_title(check_plain($project->name));

  $css = array(backdrop_get_path('module', 'drop_suite') . '/drop_suite.css');
  if (module_exists('drop_tickets')) {
    $css[] = backdrop_get_path('module', 'drop_tickets') . '/drop_tickets.css';
  }
  $output = array(
    '#attached' => array('css' => $css),
  );

  // Get extra field display settings.
  $display = field_extra_fields_get_display('drop_project', 'drop_project', 'default');

  // Actions bar: each link follows the same access as its page, so people a
  // module allows to edit (see hook_drop_project_access()) see Edit too.
  $actions = '';
  if (drop_suite_project_access('update', $project)) {
    $actions .= l(t('Edit project'), 'drop/projects/' . $project->pid . '/edit', drop_suite_return_link_options());
  }
  if (drop_suite_project_access('delete', $project)) {
    $actions .= l(t('Delete'), 'drop/projects/' . $project->pid . '/delete');
  }
  if ($actions) {
    $output['actions'] = array(
      '#markup' => '<div class="drop-page-actions">' . $actions . '</div>',
      '#weight' => -20,
    );
  }

  // Build a single render array for all fields (base properties + Field API).
  // Each element gets a #weight from the Manage Display settings so they
  // interleave correctly when the site architect reorders them.
  $fields_output = array(
    '#prefix' => '<div class="drop-meta-section drop-meta-fields">',
    '#suffix' => '</div>',
  );

  // Prefix.
  if (!empty($project->prefix) && (!isset($display['prefix']) || $display['prefix']['visible'])) {
    $fields_output['prefix'] = array(
      '#markup' => '<div class="drop-meta-row">'
        . '<span class="drop-meta-label">' . t('Prefix') . '</span>'
        . '<span class="drop-meta-value"><code>' . check_plain($project->prefix) . '</code></span>'
        . '</div>',
      '#weight' => isset($display['prefix']['weight']) ? $display['prefix']['weight'] : -5,
    );
  }

  // Contact — only when CRM is enabled.
  if (module_exists('drop_crm') && (!isset($display['contact']) || $display['contact']['visible'])) {
    $contact_html = '—';
    if (!empty($project->cid)) {
      $contacts = entity_load('crm_contact', array((int) $project->cid));
      if ($contacts) {
        $contact = reset($contacts);
        $contact_html = l(check_plain($contact->name), 'drop/crm/contact/' . $project->cid);
      }
    }
    $fields_output['contact'] = array(
      '#markup' => '<div class="drop-meta-row">'
        . '<span class="drop-meta-label">' . t('Contact') . '</span>'
        . '<span class="drop-meta-value">' . $contact_html . '</span>'
        . '</div>',
      '#weight' => isset($display['contact']['weight']) ? $display['contact']['weight'] : 0,
    );
  }

  // Site URL.
  if (!empty($project->site_url) && (!isset($display['site_url']) || $display['site_url']['visible'])) {
    $fields_output['site_url'] = array(
      '#markup' => '<div class="drop-meta-row">'
        . '<span class="drop-meta-label">' . t('Website') . '</span>'
        . '<span class="drop-meta-value">' . l(check_plain($project->site_url), $project->site_url, array('external' => TRUE)) . '</span>'
        . '</div>',
      '#weight' => isset($display['site_url']['weight']) ? $display['site_url']['weight'] : 5,
    );
  }

  // Platform — only rendered when drop_monitor is enabled. The column is
  // owned by drop_monitor; showing it without drop_monitor makes no sense.
  if (module_exists('drop_monitor') && !empty($project->platform) && (!isset($display['platform']) || $display['platform']['visible'])) {
    $platform_labels = drop_suite_platform_options();
    $platform_text = isset($platform_labels[$project->platform]) ? $platform_labels[$project->platform] : check_plain($project->platform);
    $fields_output['platform'] = array(
      '#markup' => '<div class="drop-meta-row">'
        . '<span class="drop-meta-label">' . t('Platform') . '</span>'
        . '<span class="drop-meta-value">' . $platform_text . '</span>'
        . '</div>',
      '#weight' => isset($display['platform']['weight']) ? $display['platform']['weight'] : 6,
    );
  }

  // Site health — from Drop Monitor agent data.
  if (module_exists('drop_monitor') && !empty($project->server_sid) && !empty($project->agent_site_key)
    && (!isset($display['site_health']) || $display['site_health']['visible'])) {
    $health_html = _drop_suite_project_health_card($project);
    if ($health_html) {
      $fields_output['site_health'] = array(
        '#markup' => $health_html,
        '#weight' => isset($display['site_health']['weight']) ? $display['site_health']['weight'] : 8,
      );
    }
  }

  // Uptime summary — from Drop Monitor uptime checks.
  if (module_exists('drop_monitor') && !empty($project->site_url)
    && (!isset($display['uptime']) || $display['uptime']['visible'])) {
    $uptime_html = _drop_suite_project_uptime_summary($project);
    if ($uptime_html) {
      $fields_output['uptime'] = array(
        '#markup' => $uptime_html,
        '#weight' => isset($display['uptime']['weight']) ? $display['uptime']['weight'] : 9,
      );
    }
  }

  // Status (archived indicator).
  if (!$project->active && (!isset($display['status']) || $display['status']['visible'])) {
    $fields_output['status'] = array(
      '#markup' => '<div class="drop-meta-row">'
        . '<span class="drop-meta-label">' . t('Status') . '</span>'
        . '<span class="drop-meta-value"><span class="drop_crm-project-archived">' . t('Archived') . '</span></span>'
        . '</div>',
      '#weight' => isset($display['status']['weight']) ? $display['status']['weight'] : 10,
    );
  }

  // Merge in Field API fields so they sort alongside base properties.
  // Prepare view first: formatters such as entity reference load the
  // referenced entities and check access there, and skip every item
  // without it.
  $view_entities = array($project->pid => $project);
  field_attach_prepare_view('drop_project', $view_entities, 'default');
  entity_prepare_view('drop_project', $view_entities);
  $field_output = field_attach_view('drop_project', $project, 'default');
  if (!empty($field_output)) {
    foreach (element_children($field_output) as $field_name) {
      $fields_output[$field_name] = $field_output[$field_name];
    }
  }

  $output['fields'] = $fields_output;

  // Tickets for this project.
  if (module_exists('drop_tickets') && (!isset($display['tickets']) || $display['tickets']['visible'])) {
    $status_options = drop_tickets_status_options();
    $type_options   = drop_tickets_type_options();

    // Status filter: the shared status dropdown used on the other ticket
    // lists (see style-guide.md, Filters). Empty means active tickets only.
    // The old "all" value from status-link URLs maps to "All tickets".
    $status_filter = isset($_GET['status']) ? $_GET['status'] : '';
    if ($status_filter === 'all') {
      $status_filter = 'all_tickets';
    }
    $valid_statuses = array_merge(array('', 'all_tickets', 'imported'), array_keys($status_options));
    if (!in_array($status_filter, $valid_statuses, TRUE)) {
      $status_filter = '';
    }

    $filter_form = '<div class="drop-tickets-filter-row">'
      . '<form method="get" action="' . url('drop/projects/' . $project->pid) . '" class="drop-tickets-filter-form">'
      . '<select name="status" class="drop-tickets-filter-select" aria-label="' . t('Status') . '" onchange="this.form.submit()">'
      . _drop_tickets_status_select_html($status_filter)
      . '</select>'
      . '<noscript><button type="submit">' . t('Filter') . '</button></noscript>'
      . '</form>'
      . '</div>';

    $query = db_select('drop_ticket', 't')
      ->addTag('drop_ticket_access')
      ->fields('t')
      ->condition('t.pid', $project->pid)
      ->orderBy('t.priority', 'DESC')
      ->orderBy('t.created', 'ASC');

    if ($status_filter === 'imported') {
      $query->isNotNull('t.import_id');
    }
    else {
      $query->isNull('t.import_id');
      if ($status_filter === '') {
        // "All active": open work plus discussions that aren't concluded.
        // (Discussion tickets have statuses of their own.)
        $active = drop_tickets_active_statuses();
        if (function_exists('drop_tickets_active_discussion_statuses')) {
          $active = array_merge($active, drop_tickets_active_discussion_statuses());
        }
        $query->condition('t.status', $active, 'IN');
      }
      elseif ($status_filter !== 'all_tickets') {
        $query->condition('t.status', $status_filter);
      }
    }

    $tickets = $query->extend('PagerDefault')->limit(25)->execute()->fetchAll();

    $assignee_uids = array_filter(array_unique(array_column((array) $tickets, 'assignee_uid')));
    $assignees     = $assignee_uids ? user_load_multiple($assignee_uids) : array();

    $rows = array();
    foreach ($tickets as $ticket) {
      $tlabel       = drop_tickets_ticket_label($ticket, $project);
      $type_label   = isset($type_options[$ticket->type]) ? $type_options[$ticket->type] : $ticket->type;
      $status_label = isset($status_options[$ticket->status]) ? $status_options[$ticket->status] : $ticket->status;
      $assignee     = (!empty($ticket->assignee_uid) && isset($assignees[$ticket->assignee_uid]))
        ? check_plain($assignees[$ticket->assignee_uid]->name) : '—';
      $row_classes  = array('drop-priority-' . drop_suite_priority_class($ticket->priority));
      // Milestones stand out the same way as on the main ticket list.
      $marker = function_exists('drop_tickets_milestone_marker') ? drop_tickets_milestone_marker($ticket) : '';
      if ($ticket->type === 'milestone') {
        $row_classes[] = 'drop-tickets-row--milestone';
      }

      $rows[] = array(
        'data' => array(
          array('data' => $marker . '<span class="drop-tickets-ticket-id">' . check_plain($tlabel) . '</span>'),
          array('data' => l($ticket->title, 'drop/tickets/' . $ticket->tid), 'class' => array('drop-tickets-col-title')),
          array('data' => '<span class="drop-tickets-type drop-tickets-type--' . check_plain($ticket->type) . '">' . check_plain($type_label) . '</span>'),
          array('data' => '<span class="drop-tickets-status drop-tickets-status--' . check_plain($ticket->status) . '">' . check_plain($status_label) . '</span>'),
          array('data' => $assignee),
          array('data' => l(t('Edit'), 'drop/tickets/' . $ticket->tid . '/edit')),
        ),
        'class' => $row_classes,
      );
    }

    $ticket_count_q = db_select('drop_ticket', 't')
      ->addTag('drop_ticket_access')
      ->condition('t.pid', $project->pid);
    $ticket_count = $ticket_count_q->countQuery()->execute()->fetchField();

    // Add a ticket, milestone or discussion to this project, each in a modal
    // (Drop Tickets lists the forms as modal paths). Saving reloads this page.
    // A kind shows only when its form exists (older Drop Tickets has only
    // the ticket form) and the person may use it.
    $add_links = array();
    foreach (array(
      'drop/tickets/add' => t('Add ticket'),
      'drop/tickets/add/milestone' => t('Add milestone'),
      'drop/tickets/add/discussion' => t('Add discussion'),
    ) as $add_path => $add_label) {
      $router_item = menu_get_item($add_path);
      if (!$router_item || $router_item['path'] !== $add_path || empty($router_item['access'])) {
        continue;
      }
      $add_options = drop_suite_return_link_options(array(
        'query' => array('pid' => $project->pid),
        'attributes' => array('class' => array('drop-section-add')),
      ));
      drop_suite_modal_link_options($add_path, $add_options);
      $add_links[] = l($add_label, $add_path, $add_options);
    }
    $add_link = $add_links ? '<span class="drop-section-add-group">' . implode(' ', $add_links) . '</span>' : '';

    if (empty($rows)) {
      $empty = $ticket_count ? t('No tickets match this filter.') : t('No tickets yet.');
      $rows[] = array(
        array('data' => $empty, 'colspan' => 6, 'class' => array('drop-tickets-empty')),
      );
    }

    // The related-list section (style-guide.md, Related lists on entity
    // pages): count in the title, the add link on the right, the filter,
    // table and pager inside.
    $output['tickets'] = array(
      '#weight' => isset($display['tickets']['weight']) ? $display['tickets']['weight'] : 20,
      '#prefix' => drop_suite_section_prefix(t('Tickets'), $add_link, TRUE, $ticket_count),
      '#suffix' => drop_suite_section_suffix(),
      'filter' => array('#markup' => $filter_form, '#weight' => 0),
      'table' => array(
        '#theme'      => 'table',
        '#header'     => array(t('ID'), t('Title'), t('Type'), t('Status'), t('Assignee'), t('Actions')),
        '#rows'       => $rows,
        '#attributes' => array('class' => array('drop-tickets-list')),
        '#weight'     => 1,
      ),
      'pager' => array('#theme' => 'pager', '#weight' => 2),
    );
  }

  // Last on the page, after the ticket list and its pager.
  $output['back'] = array(
    '#markup' => '<p>' . l(t('← All projects'), 'drop/projects') . '</p>',
    '#weight' => 100,
  );

  return $output;
}

// ---------------------------------------------------------------------------
// Project add/edit form
// ---------------------------------------------------------------------------

/**
 * Form: add or edit a project.
 *
 * @param DropProject|null $project
 *   Existing project for editing, or NULL to add.
 */
function drop_suite_project_form($form, &$form_state, $project = NULL) {
  $is_edit = !empty($project);

  $form['#attached']['css'][] = backdrop_get_path('module', 'drop_suite') . '/drop_suite.css';

  if ($is_edit) {
    backdrop_set_breadcrumb(array(
      l(t('Home'), '<front>'),
      l(t('Drop Suite'), 'drop'),
      l(t('Projects'), 'drop/projects'),
      l($project->name, 'drop/projects/' . $project->pid),
    ));
  }
  else {
    backdrop_set_breadcrumb(array(
      l(t('Home'), '<front>'),
      l(t('Drop Suite'), 'drop'),
      l(t('Projects'), 'drop/projects'),
    ));
  }

  $form['#project'] = $project;

  // Name and (from Drop Tickets) the ticket prefix share one row.
  $form['identity'] = array(
    '#type'       => 'container',
    '#attributes' => array('class' => array('drop-form-row')),
    '#weight'     => -20,
  );
  $form['identity']['name'] = array(
    '#type'          => 'textfield',
    '#title'         => t('Project name'),
    '#default_value' => $is_edit ? $project->name : '',
    '#required'      => TRUE,
    '#size'          => 50,
    '#maxlength'     => 255,
  );

  // Contact and website share one row.
  $form['links'] = array(
    '#type'       => 'container',
    '#attributes' => array('class' => array('drop-form-row')),
    '#weight'     => -18,
  );

  // Contact autocomplete — only when CRM is enabled.
  if (module_exists('drop_crm')) {
    $default_contact = '';
    if ($is_edit && !empty($project->cid)) {
      $contacts = entity_load('crm_contact', array((int) $project->cid));
      if ($contacts) {
        $contact = reset($contacts);
        $default_contact = $contact->name . ' [cid:' . $project->cid . ']';
      }
    }
    $form['links']['cid_autocomplete'] = array(
      '#type'              => 'textfield',
      '#title'             => t('Contact'),
      '#default_value'     => $default_contact,
      '#autocomplete_path' => 'drop/crm/autocomplete/contacts',
      '#size'              => 40,
      '#maxlength'         => 300,
    );
  }

  $form['links']['site_url'] = array(
    '#type'          => 'textfield',
    '#title'         => t('Website URL'),
    '#default_value' => $is_edit && !empty($project->site_url) ? $project->site_url : '',
    '#size'          => 50,
    '#maxlength'     => 255,
    '#placeholder'   => 'https://',
  );

  // Platform / Health URL / Gentle monitoring / Check interval fields
  // are now owned by drop_monitor — see drop_monitor_form_drop_suite_project_form_alter().
  // They only render when drop_monitor is enabled.

  // Server monitoring link — only when Drop Monitor is enabled.
  if (module_exists('drop_monitor')) {
    $servers = drop_monitor_get_servers(TRUE);
    $server_options = array('' => t('— None —'));
    foreach ($servers as $srv) {
      $server_options[$srv->sid] = $srv->label;
    }

    $default_sid = $is_edit && !empty($project->server_sid) ? $project->server_sid : '';

    $form['monitoring'] = array(
      '#type' => 'fieldset',
      '#title' => t('Monitoring'),
      '#collapsible' => TRUE,
      '#collapsed' => empty($default_sid),
      '#weight' => 40,
    );

    // Server, monitored site and the Drop Monitor fields (added by
    // drop_monitor_form_drop_suite_project_form_alter()) share this fieldset.
    // The fieldset is not a #tree: the two server fields keep their values
    // under 'monitoring' through explicit #parents.
    $form['monitoring']['server_row'] = array(
      '#type' => 'container',
      '#attributes' => array('class' => array('drop-form-row')),
      '#weight' => 10,
    );

    $form['monitoring']['server_row']['server_sid'] = array(
      '#type' => 'select',
      '#title' => t('Server'),
      '#options' => $server_options,
      '#default_value' => $default_sid,
      '#parents' => array('monitoring', 'server_sid'),
      '#ajax' => array(
        'callback' => 'drop_suite_project_form_site_keys_ajax',
        'wrapper' => 'agent-site-key-wrapper',
      ),
    );

    // Determine which server to load site keys for.
    $selected_sid = isset($form_state['values']['monitoring']['server_sid'])
      ? $form_state['values']['monitoring']['server_sid']
      : $default_sid;

    $site_key_options = array('' => t('— None —'));
    if (!empty($selected_sid)) {
      $site_key_options += _drop_suite_get_agent_site_keys($selected_sid);
    }

    $form['monitoring']['server_row']['agent_site_key'] = array(
      '#type' => 'select',
      '#title' => t('Monitored site'),
      '#options' => $site_key_options,
      '#default_value' => $is_edit && !empty($project->agent_site_key) ? $project->agent_site_key : '',
      '#parents' => array('monitoring', 'agent_site_key'),
      '#prefix' => '<div id="agent-site-key-wrapper">',
      '#suffix' => '</div>',
    );
  }

  $form['active'] = array(
    '#type'          => 'checkbox',
    '#title'         => t('Active'),
    '#description'   => t('Uncheck to archive the project: it is no longer offered when choosing a project. Existing tickets and records keep it.'),
    '#default_value' => $is_edit ? $project->active : 1,
    '#weight'        => 50,
  );

  if ($is_edit) {
    $form['pid'] = array('#type' => 'hidden', '#value' => $project->pid);
  }

  // Attach Field API fields (custom fields added via Manage Fields).
  $entity = $is_edit ? $project : entity_create('drop_project', array());
  field_attach_form('drop_project', $entity, $form, $form_state);

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type'  => 'submit',
    '#value' => $is_edit ? t('Save') : t('Add project'),
  );
  $form['actions']['cancel'] = drop_suite_cancel_link($is_edit ? 'drop/projects/' . $project->pid : 'drop/projects');

  return $form;
}

/**
 * Validation handler for drop_suite_project_form().
 */
function drop_suite_project_form_validate($form, &$form_state) {
  // Contact: resolve the autocomplete text to a contact ID, or report an
  // error. Text that matches no contact used to be dropped silently.
  if (isset($form_state['values']['cid_autocomplete'])) {
    $cid = _drop_suite_project_resolve_contact($form_state['values']['cid_autocomplete']);
    if ($cid === FALSE) {
      form_set_error('cid_autocomplete', t('No CRM contact matches %text. Choose a contact from the suggestions, or add the contact to the CRM first.', array(
        '%text' => trim($form_state['values']['cid_autocomplete']),
      )));
    }
    else {
      $form_state['drop_project_cid'] = $cid;
    }
  }

  // Validate Field API fields added through Manage Fields.
  $entity = isset($form['#project']) ? $form['#project'] : entity_create('drop_project', array());
  field_attach_form_validate('drop_project', $entity, $form, $form_state);

  $name = trim($form_state['values']['name']);
  if ($name === '') {
    return;
  }
  $pid = !empty($form_state['values']['pid']) ? (int) $form_state['values']['pid'] : 0;

  $query = db_select('drop_project', 'p')
    ->fields('p', array('pid', 'name'))
    ->condition('p.name', $name);
  if ($pid) {
    $query->condition('p.pid', $pid, '!=');
  }
  $existing = $query->execute()->fetchObject();
  if ($existing) {
    $link = l($existing->name, 'drop/projects/' . $existing->pid);
    form_set_error('name', t('A project named "!name" already exists: !link', array(
      '!name' => check_plain($name),
      '!link' => $link,
    )));
  }
}

/**
 * Resolves the project form's contact autocomplete text to a contact ID.
 *
 * Accepts a picked suggestion ("Name [cid:N]") or a typed name that matches
 * exactly one contact.
 *
 * @param string $text
 *   The submitted autocomplete text.
 *
 * @return int|null|false
 *   The contact ID, NULL when the field is empty, or FALSE when the text
 *   matches no contact (or several with the same name).
 */
function _drop_suite_project_resolve_contact($text) {
  $text = trim($text);
  if ($text === '') {
    return NULL;
  }
  if (preg_match('/\[cid:(\d+)\]\s*$/', $text, $m)) {
    $exists = db_query('SELECT cid FROM {crm_contact} WHERE cid = :cid', array(':cid' => (int) $m[1]))->fetchField();
    return $exists ? (int) $exists : FALSE;
  }
  $cids = db_query_range('SELECT cid FROM {crm_contact} WHERE name = :name', 0, 2, array(':name' => $text))->fetchCol();
  return count($cids) === 1 ? (int) $cids[0] : FALSE;
}

/**
 * Submit handler for drop_suite_project_form().
 */
function drop_suite_project_form_submit($form, &$form_state) {
  $values = $form_state['values'];

  if (!empty($values['pid'])) {
    $projects = entity_load('drop_project', array($values['pid']));
    $project  = $projects ? reset($projects) : entity_create('drop_project', array());
  }
  else {
    $project = entity_create('drop_project', array());
  }

  $project->name            = trim($values['name']);
  $project->site_url        = trim($values['site_url']);
  $project->active          = (int) $values['active'];

  // Dropmonitor-owned fields: only present when drop_monitor is enabled
  // and added them to the form via hook_form_alter.
  if (isset($values['platform'])) {
    $project->platform = $values['platform'];
  }
  if (isset($values['health_url'])) {
    $project->health_url = trim($values['health_url']);
  }
  if (isset($values['gentle_monitor'])) {
    $project->gentle_monitor = (int) $values['gentle_monitor'];
  }
  if (isset($values['check_interval'])) {
    $project->check_interval = (int) $values['check_interval'];
  }
  if (isset($values['monitoring'])) {
    $project->server_sid = !empty($values['monitoring']['server_sid']) ? (int) $values['monitoring']['server_sid'] : NULL;
    $project->agent_site_key = !empty($values['monitoring']['agent_site_key']) ? $values['monitoring']['agent_site_key'] : '';
  }

  // Contact ID resolved in validation (only present when CRM is enabled).
  if (isset($values['cid_autocomplete'])) {
    $project->cid = isset($form_state['drop_project_cid']) ? $form_state['drop_project_cid'] : NULL;
  }

  // Save Field API values.
  field_attach_submit('drop_project', $project, $form, $form_state);

  $project->save();

  backdrop_set_message(t('Project !link saved.', array('!link' => l($project->name, 'drop/projects/' . $project->pid))));
  $form_state['redirect'] = 'drop/projects';
}

/**
 * AJAX callback: returns the agent_site_key dropdown for the selected server.
 */
function drop_suite_project_form_site_keys_ajax($form, $form_state) {
  return $form['monitoring']['server_row']['agent_site_key'];
}

/**
 * Returns available site keys from a server's latest agent check data.
 *
 * @param int $sid
 *   Server ID.
 *
 * @return array
 *   Associative array of site_key => site_key for use as #options.
 */
function _drop_suite_get_agent_site_keys($sid) {
  $options = array();

  $check = db_select('drop_monitor_check', 'c')
    ->fields('c', array('data'))
    ->condition('sid', $sid)
    ->condition('check_type', 'agent')
    ->execute()
    ->fetchField();

  if ($check) {
    $data = json_decode($check, TRUE);
    if (!empty($data['sites'])) {
      foreach (array_keys($data['sites']) as $key) {
        $options[$key] = $key;
      }
      ksort($options);
    }
  }

  return $options;
}

/**
 * Renders a site health card from Drop Monitor agent data for a project.
 *
 * @param object $project
 *   The project object with server_sid and agent_site_key set.
 *
 * @return string|FALSE
 *   HTML string, or FALSE if no data available.
 */
function _drop_suite_project_health_card($project) {
  $check = db_select('drop_monitor_check', 'c')
    ->fields('c', array('data', 'checked'))
    ->condition('sid', $project->server_sid)
    ->condition('check_type', 'agent')
    ->execute()
    ->fetchObject();

  if (!$check) {
    return FALSE;
  }

  $data = json_decode($check->data, TRUE);
  if (empty($data['sites'][$project->agent_site_key])) {
    return FALSE;
  }

  $site = $data['sites'][$project->agent_site_key];
  $items = array();

  // HTTP status.
  if (isset($site['http']['status'])) {
    $class = $site['http']['status'] === 'up' ? 'drop-monitor-up' : 'drop-monitor-down';
    $value = '<span class="' . $class . '">' . strtoupper($site['http']['status']) . '</span>';
    if (isset($site['http']['response_ms'])) {
      $value .= ' (' . $site['http']['response_ms'] . 'ms)';
    }
    $items[] = '<span class="drop-meta-label">' . t('HTTP') . '</span> ' . $value;
  }

  // Core version and update status.
  if (!empty($site['core_update'])) {
    $cu = $site['core_update'];
    $version = isset($cu['current']) ? check_plain($cu['current']) : '';
    if (!empty($cu['update_available']) && !empty($cu['latest'])) {
      $latest = check_plain($cu['latest']);
      if (!empty($cu['security'])) {
        $version .= ' &rarr; ' . $latest . ' <span class="drop-monitor-site-security">(' . t('security update') . ')</span>';
      }
      else {
        $version .= ' &rarr; ' . $latest . ' <span class="drop-monitor-site-update">(' . t('update available') . ')</span>';
      }
    }
    $items[] = '<span class="drop-meta-label">' . t('Core') . '</span> ' . $version;
  }

  // Database size.
  if (isset($site['db_size_mb'])) {
    $items[] = '<span class="drop-meta-label">' . t('Database') . '</span> ' . $site['db_size_mb'] . ' MB';
  }

  // Watchdog errors.
  if (isset($site['watchdog_errors_24h'])) {
    $value = $site['watchdog_errors_24h'];
    if ($value > 0) {
      $value = '<span class="drop-monitor-site-errors">' . $value . '</span>';
    }
    $items[] = '<span class="drop-meta-label">' . t('Errors (24h)') . '</span> ' . $value;
  }

  // Cron.
  if (isset($site['cron_last'])) {
    $age = REQUEST_TIME - $site['cron_last'];
    $cron_text = format_interval($age, 1) . ' ' . t('ago');
    if ($age > 86400) {
      $cron_text = '<span class="drop-monitor-site-errors">' . $cron_text . '</span>';
    }
    $items[] = '<span class="drop-meta-label">' . t('Last cron') . '</span> ' . $cron_text;
  }

  if (empty($items)) {
    return FALSE;
  }

  // Determine if there's an actionable issue that warrants auto-opening.
  $has_issue = FALSE;
  if (!empty($site['core_update']['security'])) {
    $has_issue = TRUE;
  }
  if (isset($site['watchdog_errors_24h']) && $site['watchdog_errors_24h'] > 0) {
    $has_issue = TRUE;
  }
  if (isset($site['http']['status']) && $site['http']['status'] !== 'up') {
    $has_issue = TRUE;
  }
  if (isset($site['cron_last']) && (REQUEST_TIME - $site['cron_last']) > 86400) {
    $has_issue = TRUE;
  }

  // Build summary text for the collapsed state — focus on update status.
  if (!empty($site['core_update']['security'])) {
    $summary_status = ' &mdash; <span class="drop-monitor-site-security">' . t('Needs security update') . '</span>';
  }
  elseif (!empty($site['core_update']['update_available'])) {
    $summary_status = ' &mdash; <span class="drop-monitor-site-update">' . t('Update available') . '</span>';
  }
  else {
    $summary_status = ' &mdash; ' . t('Up to date');
  }

  // Link to server detail page.
  $server = drop_monitor_server_load($project->server_sid);
  $server_link = $server ? l(check_plain($server->label), 'drop/monitor/server/' . $project->server_sid) : '';

  $age_text = format_interval(REQUEST_TIME - $check->checked, 1) . ' ' . t('ago');

  $open_attr = $has_issue ? ' open' : '';
  $output = '<details class="drop-details"' . $open_attr . '>';
  $output .= '<summary class="drop-details-summary">' . t('Site health') . $summary_status . '</summary>';
  $output .= '<div class="drop-details-body">' . implode('<br>', $items) . '</div>';
  $output .= '<div class="drop-details-meta">';
  if ($server_link) {
    $output .= t('Server: !server', array('!server' => $server_link)) . ' &middot; ';
  }
  $output .= t('Updated @time', array('@time' => $age_text));
  $output .= '</div>';
  $output .= '</details>';

  return $output;
}

/**
 * Renders an uptime summary for a project.
 *
 * Shows current status, 14-day uptime percentage, and a link to the detail
 * page. Uses the same data as the Uptime dashboard.
 *
 * @param object $project
 *   The project object (must have pid and site_url).
 *
 * @return string|FALSE
 *   HTML string, or FALSE if no uptime data available.
 */
function _drop_suite_project_uptime_summary($project) {
  module_load_include('inc', 'drop_monitor', 'drop_monitor.uptime');

  $pct = drop_monitor_uptime_percentage($project->pid, 14);

  // Get the latest check.
  $latest = db_select('drop_monitor_uptime', 'u')
    ->fields('u')
    ->condition('pid', $project->pid)
    ->orderBy('checked', 'DESC')
    ->range(0, 1)
    ->execute()
    ->fetchObject();

  if (!$latest) {
    return FALSE;
  }

  $items = array();

  // Current status.
  $is_up = (int) $latest->status;
  if ($is_up) {
    $status = '<span class="drop-monitor-up">' . t('UP') . '</span>';
    $status .= ' (' . $latest->response_code . ', ' . $latest->response_ms . 'ms)';
  }
  else {
    $status = '<span class="drop-monitor-down">' . t('DOWN') . '</span>';
    $status .= ' (' . $latest->response_code . ')';
  }
  $items[] = '<span class="drop-meta-label">' . t('Status') . '</span> ' . $status;

  // 14-day uptime.
  if ($pct !== NULL) {
    $pct_class = $pct >= 99.5 ? 'drop-monitor-up' : ($pct >= 95 ? 'drop-monitor-site-update' : 'drop-monitor-down');
    $items[] = '<span class="drop-meta-label">' . t('Uptime (14d)') . '</span> '
      . '<span class="' . $pct_class . '">' . $pct . '%</span>';
  }

  // Last checked.
  $items[] = '<span class="drop-meta-label">' . t('Last check') . '</span> '
    . format_interval(REQUEST_TIME - $latest->checked, 1) . ' ' . t('ago');

  // Summary status for the collapsed state.
  $summary_parts = array();
  if ($is_up) {
    $summary_parts[] = '<span class="drop-monitor-up">' . t('UP') . '</span>';
  }
  else {
    $summary_parts[] = '<span class="drop-monitor-down">' . t('DOWN') . '</span>';
  }
  if ($pct !== NULL) {
    $summary_parts[] = $pct . '%';
  }
  $summary_status = ' &mdash; ' . implode(' &middot; ', $summary_parts);

  // Auto-open if site is down or uptime is poor.
  $has_issue = !$is_up || ($pct !== NULL && $pct < 99.5);
  $open_attr = $has_issue ? ' open' : '';

  $output = '<details class="drop-details"' . $open_attr . '>';
  $output .= '<summary class="drop-details-summary">' . t('Uptime') . $summary_status . '</summary>';
  $output .= '<div class="drop-details-body">' . implode('<br>', $items) . '</div>';
  $output .= '<div class="drop-details-meta">';
  $output .= l(t('View uptime log'), 'drop/monitor/uptime/' . $project->pid);
  $output .= '</div>';
  $output .= '</details>';

  return $output;
}

// ---------------------------------------------------------------------------
// Project delete
// ---------------------------------------------------------------------------

/**
 * Form: confirm deletion of a project.
 */
function drop_suite_project_delete_form($form, &$form_state, DropProject $project) {
  $form['#project'] = $project;
  return confirm_form(
    $form,
    t('Delete the project %name?', array('%name' => $project->name)),
    'drop/projects',
    t('All time entries for this project will remain but will show as unknown project. This action cannot be undone.'),
    t('Delete'),
    t('Cancel')
  );
}

/**
 * Submit handler for drop_suite_project_delete_form().
 */
function drop_suite_project_delete_form_submit($form, &$form_state) {
  $project = $form['#project'];
  $project->delete();
  backdrop_set_message(t('Project %name deleted.', array('%name' => $project->name)));
  $form_state['redirect'] = 'drop/projects';
}

// ---------------------------------------------------------------------------
// Drop Suite settings form
// ---------------------------------------------------------------------------

/**
 * Form callback for Drop Suite settings.
 */
function drop_suite_settings_form($form, &$form_state) {
  $config = config('drop_suite.settings');

  $form['site_use'] = array(
    '#type' => 'fieldset',
    '#title' => t('Site use'),
    '#collapsible' => TRUE,
    '#collapsed' => !drop_suite_is_drop_only(),
  );
  $form['site_use']['drop_only'] = array(
    '#type' => 'checkbox',
    '#title' => t('Use this site only for Drop Suite'),
    '#default_value' => drop_suite_is_drop_only(),
    '#description' => t('For sites without a public website. Drop Suite becomes the home page, people who are not logged in are asked to log in, and the "Website" link leaves the menu. Published content that visitors may see stays public: unpublish pages you no longer need. Turning this off brings back the earlier home page.'),
  );

  $has_image = module_exists('image');
  $has_private = (bool) config_get('system.core', 'file_private_path');
  $form['directory'] = array(
    '#type' => 'fieldset',
    '#title' => t('Directory'),
    '#collapsible' => TRUE,
    '#collapsed' => !drop_suite_profiles_enabled(),
  );
  $form['directory']['profiles'] = array(
    '#type' => 'checkbox',
    '#title' => t('Colleague profiles'),
    '#default_value' => drop_suite_profiles_enabled(),
    '#disabled' => !$has_image && !drop_suite_profiles_enabled(),
    '#description' => t('People can introduce themselves: photo, what they do, location, languages and how to reach them. Everyone who can open the Directory sees what others fill in; visitors never do. Turning this off hides profiles and keeps what people wrote.'),
  );
  if (!$has_image) {
    $form['directory']['profiles']['#description'] .= ' ' . t('Needs the Image module, which is off.');
  }
  elseif (!$has_private && !drop_suite_profiles_enabled()) {
    $form['directory']['profiles']['#description'] .= ' <strong>' . t('Set a <a href="@url">private files directory</a> first: without one, anyone who has the address of a photo can open it.', array('@url' => url('admin/config/media/file-system'))) . '</strong>';
  }
  if (drop_suite_profiles_enabled() && module_exists('field_ui') && user_access('administer account settings')) {
    $form['directory']['profile_fields'] = array(
      '#markup' => '<p>' . t('To change what people can fill in, <a href="@fields">manage the account fields</a>. Fields shown in the <a href="@display">Drop Suite profile display</a> are part of the profile.', array(
        '@fields' => url('admin/config/people/manage/fields'),
        '@display' => url('admin/config/people/manage/display/drop_profile'),
      )) . '</p>',
    );
  }

  $form['page_layout'] = array(
    '#type' => 'fieldset',
    '#title' => t('Page layout'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['page_layout']['nav_position'] = array(
    '#type'          => 'radios',
    '#title'         => t('Navigation'),
    '#options'       => array(
      'side' => t('Side menu: the Drop Suite menu runs down the left of the page, and pages use the full width.'),
      'top'  => t('Top bar: the Drop Suite menu is a bar across the top, and pages are centred.'),
    ),
    '#default_value' => drop_suite_nav_position(),
    '#description'   => t('Applies to everyone, on every page that uses the Drop Suite app layout.'),
  );
  $form['page_layout']['narrow_page_width'] = array(
    '#type'          => 'number',
    '#title'         => t('Narrow page width'),
    '#description'   => t('Maximum width in pixels for pages that work better at a narrower width (e.g. Meeting, Settings). Set to 0 for no limit.'),
    '#default_value' => $config->get('narrow_page_width'),
    '#min'           => 0,
    '#max'           => 2400,
    '#field_suffix'  => 'px',
  );

  // The agenda lists tasks and tickets, so the option only makes sense when
  // drop_tasks or drop_tickets is enabled.
  $form['meeting_agenda'] = array(
    '#access' => drop_suite_meeting_available(),
    '#type' => 'fieldset',
    '#title' => t('Meeting Agenda'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['meeting_agenda']['meeting_enabled'] = array(
    '#type' => 'checkbox',
    '#title' => t('Enable'),
    '#description' => t('Adds a <em>Meeting</em> page to the Drop Suite nav that aggregates every task and ticket tagged <code>Meeting</code> into a single pre-meeting prep list. During a meeting, remove the tag as each item is addressed, or postpone an item to keep it off the agenda until your next meeting. Useful if you run a recurring standup or review and want one screen to walk through.'),
    '#default_value' => $config->get('meeting_enabled') !== FALSE ? $config->get('meeting_enabled') : TRUE,
  );

  $form['actions'] = array('#type' => 'actions');
  $form['actions']['submit'] = array(
    '#type'  => 'submit',
    '#value' => t('Save settings'),
  );

  return $form;
}

/**
 * Submit handler for drop_suite_settings_form().
 */
function drop_suite_settings_form_submit($form, &$form_state) {
  $config = config('drop_suite.settings');
  $config->set('nav_position', $form_state['values']['nav_position'] === 'top' ? 'top' : 'side');
  $config->set('narrow_page_width', (int) $form_state['values']['narrow_page_width']);
  if (isset($form_state['values']['meeting_enabled'])) {
    $config->set('meeting_enabled', (bool) $form_state['values']['meeting_enabled']);
  }
  _drop_suite_set_drop_only($config, (bool) $form_state['values']['drop_only']);
  $config->save();
  $profiles = (bool) $form_state['values']['profiles'];
  if ($profiles !== drop_suite_profiles_enabled()) {
    module_load_include('inc', 'drop_suite', 'drop_suite.profiles');
    _drop_suite_profiles_set($profiles);
  }
  backdrop_set_message(t('Settings saved.'));
}

/**
 * Turns "Use this site only for Drop Suite" on or off, with the home page.
 *
 * Does nothing when the setting doesn't change, so a home page someone chose
 * in the meantime is left alone.
 *
 * @param Config $config
 *   The drop_suite.settings config object; the caller saves it.
 * @param bool $drop_only
 *   The new value.
 */
function _drop_suite_set_drop_only($config, $drop_only) {
  if ($drop_only === drop_suite_is_drop_only()) {
    return;
  }
  $config->set('drop_only', $drop_only);
  $front = config_get('system.core', 'site_frontpage');
  if ($drop_only && $front !== 'drop') {
    $config->set('previous_frontpage', $front);
    config_set('system.core', 'site_frontpage', 'drop');
  }
  elseif (!$drop_only) {
    $previous = $config->get('previous_frontpage');
    if ($front === 'drop' && $previous) {
      config_set('system.core', 'site_frontpage', $previous);
    }
    $config->clear('previous_frontpage');
  }
  // Pages cached for visitors would keep the old behavior.
  cache('page')->flush();
}
