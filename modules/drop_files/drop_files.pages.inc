<?php
/**
 * @file
 * Page callbacks for Drop Files.
 */

/**
 * Page callback: main file library listing at drop/files.
 *
 * @return array
 *   A render array.
 */
function drop_files_library_page() {
  backdrop_set_title(drop_files_display_name());

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');

  $output = array(
    '#attached' => array(
      'css' => array($module_path . '/drop_files.css'),
      'js' => array($module_path . '/drop_files.js'),
    ),
  );

  // The "Upload files" action (drop_files_menu_local_tasks_alter()) opens
  // this drag-and-drop zone; without JavaScript it goes to the upload page.
  if (user_access('upload drop_files') && drop_files_upload_directory()) {
    // Drag-and-drop upload zone (hidden by default, toggled via JS).
    $config = config('drop_files.settings');
    $extensions = $config->get('allowed_extensions');
    $max_size = format_size(file_upload_max_size());

    // While the list is filtered to a project, uploads go to that project.
    $upload_pid = isset($_GET['pid']) ? drop_files_valid_project($_GET['pid']) : 0;
    $project_hint = '';
    if ($upload_pid) {
      $names = drop_files_project_names(array($upload_pid));
      $project_hint = '<p class="drop-files-dropzone-hint">' . t('Files go to the project %project.', array('%project' => $names[$upload_pid])) . '</p>';
    }

    $output['#attached']['js'][] = array(
      'type' => 'setting',
      'data' => array(
        'drop_filesUpload' => array(
          'uploadUrl' => url('drop/files/ajax-upload'),
          'token' => backdrop_get_token('drop_files_ajax_upload'),
          'projectId' => $upload_pid,
        ),
      ),
    );

    $output['dropzone'] = array(
      '#markup' => '<div id="drop-files-dropzone-wrapper" class="drop-files-dropzone-wrapper" style="display:none">'
        . '<div id="drop-files-dropzone" class="drop-files-dropzone">'
        . '<div class="drop-files-dropzone-inner">'
        . icon('upload-simple', array('attributes' => array('width' => 32, 'height' => 32)))
        . '<p>' . t('Drag and drop files here to upload') . '</p>'
        . '<p class="drop-files-dropzone-hint">' . t('or click to select files') . '</p>'
        . '<p class="drop-files-dropzone-hint">' . t('Allowed types: @ext. Max size: @size', array('@ext' => $extensions, '@size' => $max_size)) . '</p>'
        . $project_hint
        . '<input type="file" id="drop-files-file-input" multiple style="display:none">'
        . '</div>'
        . '<div class="drop-files-upload-progress" style="display:none">'
        . '<div class="drop-files-progress-text"></div>'
        . '<div class="drop-files-progress-bar"><div class="drop-files-progress-bar-fill"></div></div>'
        . '<div class="drop-files-progress-detail"></div>'
        . '</div>'
        . '</div>'
        . '</div>',
      '#weight' => -90,
    );
  }

  // Read filters from query string.
  $tag_filter = isset($_GET['tag']) ? (int) $_GET['tag'] : 0;
  $search = isset($_GET['search']) ? trim($_GET['search']) : '';
  $project_options = drop_suite_project_options();
  $project_filter = isset($_GET['pid']) ? (string) $_GET['pid'] : '';
  if ($project_filter !== 'none' && !isset($project_options[(int) $project_filter])) {
    $project_filter = '';
  }
  $kind_filter = isset($_GET['kind']) && in_array($_GET['kind'], array('file', 'link'), TRUE) ? $_GET['kind'] : '';
  $pinned_filter = !empty($_GET['pinned']) && $GLOBALS['user']->uid;

  // Build tag options for filter select.
  $vocabulary = taxonomy_vocabulary_load('file_tags');
  $tag_options = array();
  if ($vocabulary) {
    $terms = taxonomy_term_load_multiple(FALSE, array('vocabulary' => $vocabulary->machine_name));
    foreach ($terms as $term) {
      $tag_options[$term->tid] = check_plain($term->name);
    }
    asort($tag_options);
  }

  // Assemble filter form (GET-based, raw HTML) with view toggle.
  $filter_form = '<div class="drop-files-toolbar">';
  $filter_form .= '<form method="get" action="' . url('drop/files') . '" class="drop-files-filter-form">';
  $filter_form .= '<select name="tag" onchange="this.form.submit()">';
  $filter_form .= '<option value="">' . t('— All tags —') . '</option>';
  foreach ($tag_options as $tid => $name) {
    $selected = ($tag_filter === (int) $tid) ? ' selected' : '';
    $filter_form .= '<option value="' . (int) $tid . '"' . $selected . '>' . $name . '</option>';
  }
  $filter_form .= '</select>';
  if ($project_options) {
    $filter_form .= '<select name="pid" onchange="this.form.submit()" aria-label="' . t('Project') . '">';
    $filter_form .= '<option value="">' . t('— All projects —') . '</option>';
    $filter_form .= '<option value="none"' . ($project_filter === 'none' ? ' selected' : '') . '>' . t('Everyone (no project)') . '</option>';
    foreach ($project_options as $pid => $name) {
      $selected = ($project_filter === (string) $pid) ? ' selected' : '';
      $filter_form .= '<option value="' . (int) $pid . '"' . $selected . '>' . check_plain($name) . '</option>';
    }
    $filter_form .= '</select>';
  }
  $filter_form .= '<select name="kind" onchange="this.form.submit()" aria-label="' . t('Kind') . '">';
  foreach (array('' => t('— Files and links —'), 'file' => t('Uploaded files'), 'link' => t('Links')) as $value => $label) {
    $selected = ($kind_filter === $value) ? ' selected' : '';
    $filter_form .= '<option value="' . $value . '"' . $selected . '>' . $label . '</option>';
  }
  $filter_form .= '</select>';
  $filter_form .= '<input type="search" name="search" placeholder="' . t('Search files and links...') . '" value="' . check_plain($search) . '">';
  $filter_form .= '<button type="submit">' . t('Filter') . '</button>';
  if ($pinned_filter) {
    $filter_form .= '<input type="hidden" name="pinned" value="1">';
    $clear = backdrop_get_query_parameters(NULL, array('q', 'pinned', 'page'));
    $filter_form .= '<span class="drop-files-filter-badge">' . t('Pinned by me')
      . ' ' . l('×', 'drop/files', array('query' => $clear, 'attributes' => array('title' => t('Show all items'), 'aria-label' => t('Show all items')))) . '</span>';
  }
  $filter_form .= '</form>';

  // View toggle buttons.
  $filter_form .= '<div class="drop-files-view-toggle">';
  $filter_form .= '<button type="button" class="drop-files-view-btn" data-view="list" title="' . t('List view') . '">'
    . icon('list', array('attributes' => array('width' => 18, 'height' => 18)))
    . '</button>';
  $filter_form .= '<button type="button" class="drop-files-view-btn drop-files-view-btn--active" data-view="grid" title="' . t('Grid view') . '">'
    . icon('squares-four', array('attributes' => array('width' => 18, 'height' => 18)))
    . '</button>';
  $filter_form .= '</div>';
  $filter_form .= '</div>';

  $output['filter'] = array(
    '#markup' => $filter_form,
    '#weight' => -50,
  );

  // Build the item query: uploaded files and links together.
  $query = drop_files_library_query();

  if ($tag_filter) {
    $query->innerJoin('field_data_field_file_tags', 'ft', 'ft.entity_id = items.item_id AND ft.entity_type = items.item_type');
    $query->condition('ft.field_file_tags_tid', $tag_filter);
  }

  if ($search !== '') {
    $query->condition('items.title', '%' . db_like($search) . '%', 'LIKE');
  }

  if ($project_filter === 'none') {
    $query->leftJoin('drop_files_project', 'dp', 'dp.item_type = items.item_type AND dp.item_id = items.item_id');
    $query->isNull('dp.pid');
  }
  elseif ($project_filter !== '') {
    $query->innerJoin('drop_files_project', 'dp', 'dp.item_type = items.item_type AND dp.item_id = items.item_id AND dp.pid = :pid', array(':pid' => (int) $project_filter));
  }

  if ($kind_filter) {
    $query->condition('items.item_type', $kind_filter === 'file' ? 'file' : 'drop_file_link');
  }

  if ($pinned_filter) {
    $query->innerJoin('drop_files_pin', 'pin', 'pin.item_type = items.item_type AND pin.item_id = items.item_id AND pin.uid = :uid', array(':uid' => $GLOBALS['user']->uid));
  }

  $query->orderBy('items.created', 'DESC');
  $query->orderBy('items.item_id', 'DESC');
  $query = $query->extend('PagerDefault')->limit(25);

  $results = $query->execute()->fetchAll();

  if (empty($results)) {
    $output['empty'] = array(
      '#markup' => '<p class="drop-files-empty">' . ($pinned_filter ? t('You have not pinned anything that matches. Use the pin on a file or link to keep it on your dashboard.') : t('No files or links found.')) . '</p>',
    );
    return $output;
  }

  // Build table (list view).
  $header = array(
    array('data' => '', 'class' => array('drop-files-icon-cell')),
    t('File'),
    t('Tags'),
    t('Project'),
    t('Type'),
    t('Added'),
    t('Actions'),
  );

  $tags_by_item = drop_files_get_item_tags($results);
  $projects_by_item = drop_files_get_items_projects($results);
  $all_pids = array();
  foreach ($projects_by_item as $pids) {
    $all_pids = array_merge($all_pids, $pids);
  }
  $project_names = drop_files_project_names($all_pids);
  $pins = drop_files_get_items_pinned($results);
  $rows = array();
  $grid_cards = '';
  foreach ($results as $item) {
    $key = $item->item_type . ':' . $item->item_id;
    $tag_html = '';
    foreach (isset($tags_by_item[$key]) ? $tags_by_item[$key] : array() as $name) {
      $tag_html .= '<span class="drop-files-tag">' . check_plain($name) . '</span>';
    }

    $names = array();
    foreach (isset($projects_by_item[$key]) ? $projects_by_item[$key] : array() as $pid) {
      if (isset($project_names[$pid])) {
        $names[] = check_plain($project_names[$pid]);
      }
    }
    $project_html = $names ? implode(', ', $names) : '<span class="drop-files-kind">' . t('Everyone') . '</span>';

    $actions = implode(' ', drop_files_item_action_links($item));
    $pin = drop_files_pin_button($item->item_type, $item->item_id, !empty($pins[$key]));
    $open = drop_files_item_open_link($item);
    if ($item->item_type === 'drop_file_link') {
      $thumb = drop_files_link_icon($item->url, 32);
      $thumb_large = drop_files_link_icon($item->url, 120);
      $info = drop_files_link_info($item->url);
      $type = '<span class="drop-files-kind">' . check_plain($info['label']) . '</span>';
      $size = $type;
    }
    else {
      $thumb = drop_files_file_thumbnail($item, 32);
      $thumb_large = drop_files_file_thumbnail($item, 120);
      $type = check_plain(drop_files_human_type($item->filemime, $item->title))
        . ' <span class="drop-files-kind">' . format_size($item->filesize) . '</span>';
      $size = format_size($item->filesize);
    }
    $title_html = '<a href="' . check_url($open['url']) . '"' . backdrop_attributes($open['attributes']) . '>'
      . check_plain($item->title) . '</a>' . $open['mark'];

    // Table row: the name opens the file in the browser, or the link's address.
    $rows[] = array(
      'data' => array(
        array('data' => $thumb, 'class' => array('drop-files-icon-cell')),
        $title_html,
        $tag_html,
        $project_html,
        $type,
        format_date($item->created, 'short'),
        array('data' => $pin . ' ' . $actions, 'class' => array('drop-files-actions-cell')),
      ),
      'class' => array('drop-files-row--' . ($item->item_type === 'file' ? 'file' : 'link')),
    );

    // Grid card.
    $grid_cards .= '<div class="drop-files-grid-card drop-files-grid-card--' . ($item->item_type === 'file' ? 'file' : 'link') . '">';
    $grid_cards .= '<a href="' . check_url($open['url']) . '"' . backdrop_attributes($open['attributes'] + array('class' => array('drop-files-grid-card-thumb'))) . '>';
    $grid_cards .= $thumb_large;
    $grid_cards .= '</a>';
    $grid_cards .= '<div class="drop-files-grid-card-info">';
    $grid_cards .= '<a href="' . check_url($open['url']) . '"' . backdrop_attributes($open['attributes'] + array('class' => array('drop-files-grid-card-name'), 'title' => $item->title)) . '>'
      . check_plain($item->title) . '</a>' . $open['mark'];
    $grid_cards .= '<span class="drop-files-grid-card-size">' . $size . ($names ? ' · ' . implode(', ', $names) : '') . '</span>';
    $grid_cards .= '</div>';
    $grid_cards .= '<div class="drop-files-grid-card-actions">' . $pin . ' ' . $actions . '</div>';
    $grid_cards .= '</div>';
  }

  // List view (table).
  $output['list_view'] = array(
    '#markup' => '<div class="drop-files-list-view" style="display:none">'
      . theme('table', array(
        'header' => $header,
        'rows' => $rows,
        'attributes' => array('class' => array('drop-files-table')),
      ))
      . '</div>',
  );

  // Grid view.
  $output['grid_view'] = array(
    '#markup' => '<div class="drop-files-grid-view">'
      . '<div class="drop-files-grid">' . $grid_cards . '</div>'
      . '</div>',
  );

  $output['pager'] = array(
    '#markup' => theme('pager'),
  );

  return $output;
}

/**
 * Form constructor: upload a file to the library.
 */
function drop_files_upload_form($form, &$form_state) {
  backdrop_set_title(t('Upload file'));

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');
  $form['#attached']['css'][] = $module_path . '/drop_files.css';

  $config = config('drop_files.settings');
  $extensions = $config->get('allowed_extensions');
  $upload_dir = drop_files_upload_directory();
  if (!$upload_dir) {
    return array('#markup' => t('Private file storage is unavailable. Contact a site administrator.'));
  }

  $form['file'] = array(
    '#type' => 'managed_file',
    '#title' => t('File'),
    '#required' => TRUE,
    '#upload_location' => $upload_dir,
    '#upload_validators' => array(
      'file_validate_extensions' => array($extensions),
      'file_validate_size' => array(file_upload_max_size()),
    ),
    '#weight' => -20,
  );

  $form['tags'] = array(
    '#type' => 'textfield',
    '#title' => t('Tags'),
    '#description' => t('Optional tags. Separate multiple tags with commas.'),
    '#autocomplete_path' => 'taxonomy/autocomplete/field_file_tags',
    '#weight' => -10,
  );

  drop_files_add_project_element($form, 'file', 0, isset($_GET['pid']) ? drop_files_valid_project($_GET['pid']) : 0);

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Upload'),
  );
  $form['actions']['cancel'] = array(
    '#markup' => ' ' . l(t('Cancel'), 'drop/files'),
  );

  return $form;
}

/**
 * Accepts only a new upload from this account and the configured directory.
 */
function _drop_files_valid_upload($file) {
  $directory = drop_files_upload_directory();
  return $directory && $file && !$file->status && $file->uid == $GLOBALS['user']->uid &&
    backdrop_dirname($file->uri) === $directory;
}

/**
 * Submit handler: save uploaded file to the library.
 */
function drop_files_upload_form_submit($form, &$form_state) {
  $file = file_load($form_state['values']['file']);
  if (!_drop_files_valid_upload($file)) {
    backdrop_set_message(t('File upload failed.'), 'error');
    return;
  }

  // Make the file permanent.
  $file->status = FILE_STATUS_PERMANENT;
  file_save($file);

  // Register with the drop_files library.
  file_usage_add($file, 'drop_files', 'library', 1);

  // Generate PDF thumbnail if applicable.
  drop_files_generate_pdf_thumbnail($file);

  // Save tags if provided.
  $tags_string = trim($form_state['values']['tags']);
  if ($tags_string !== '') {
    $tag_names = array_map('trim', explode(',', $tags_string));
    $tag_names = array_filter($tag_names, 'strlen');
    drop_files_save_file_tags($file->fid, $tag_names);
  }

  drop_files_save_project_element($form, $form_state, 'file', $file->fid);

  backdrop_set_message(t('File !link uploaded.', array('!link' => l($file->filename, 'drop/files/' . $file->fid . '/view'))));
  $form_state['redirect'] = 'drop/files';
}

/**
 * Form constructor: edit file title and tags.
 *
 * @param object $file
 *   The file object to edit.
 */
function drop_files_edit_form($form, &$form_state, $file) {
  backdrop_set_title(t('Edit @name', array('@name' => $file->filename)), PASS_THROUGH);

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
    l($file->filename, 'drop/files/' . $file->fid . '/view'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');
  $form['#attached']['css'][] = $module_path . '/drop_files.css';

  $form['#file'] = $file;

  $form['filename'] = array(
    '#type' => 'textfield',
    '#title' => t('Filename'),
    '#default_value' => $file->filename,
    '#required' => TRUE,
    '#weight' => -20,
  );

  // Load existing tags as comma-separated string.
  $existing_tags = drop_files_get_file_tags($file->fid);
  $tag_names = array();
  foreach ($existing_tags as $tag) {
    $tag_names[] = $tag->name;
  }

  $form['tags'] = array(
    '#type' => 'textfield',
    '#title' => t('Tags'),
    '#description' => t('Separate multiple tags with commas.'),
    '#default_value' => implode(', ', $tag_names),
    '#autocomplete_path' => 'taxonomy/autocomplete/field_file_tags',
    '#weight' => -10,
  );

  drop_files_add_project_element($form, 'file', $file->fid);

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Save'),
  );
  $form['actions']['cancel'] = array(
    '#markup' => ' ' . l(t('Cancel'), 'drop/files/' . $file->fid . '/view'),
  );

  return $form;
}

/**
 * Submit handler: save file title and tags.
 */
function drop_files_edit_form_submit($form, &$form_state) {
  $file = $form['#file'];

  // Update filename if changed.
  $new_name = trim($form_state['values']['filename']);
  if ($new_name !== $file->filename) {
    $file->filename = $new_name;
    file_save($file);
  }

  // Save tags.
  $tags_string = trim($form_state['values']['tags']);
  if ($tags_string !== '') {
    $tag_names = array_map('trim', explode(',', $tags_string));
    $tag_names = array_filter($tag_names, 'strlen');
  }
  else {
    $tag_names = array();
  }
  drop_files_save_file_tags($file->fid, $tag_names);
  drop_files_save_project_element($form, $form_state, 'file', $file->fid);

  backdrop_set_message(t('File !link updated.', array('!link' => l($file->filename, 'drop/files/' . $file->fid . '/view'))));
  $form_state['redirect'] = 'drop/files/' . $file->fid . '/view';
}

/**
 * Page callback: view file details.
 *
 * @param object $file
 *   A file object from file_load().
 *
 * @return array
 *   A render array.
 */
function drop_files_file_view_page($file) {
  backdrop_set_title(check_plain($file->filename));

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');

  $output = array(
    '#attached' => array(
      'css' => array($module_path . '/drop_files.css'),
    ),
  );

  // Build detail display.
  $thumb = drop_files_file_thumbnail($file, 300, 'medium');

  $tags = drop_files_get_file_tags($file->fid);
  $tag_html = '';
  foreach ($tags as $tag) {
    $tag_html .= '<span class="drop-files-tag">' . check_plain($tag->name) . '</span>';
  }

  $account = user_load($file->uid);
  $uploader = $account ? check_plain(user_format_name($account)) : t('Unknown');

  $download_url = file_create_url($file->uri);
  $file_type = drop_files_human_type($file->filemime, $file->filename);
  $ext = strtoupper(pathinfo($file->filename, PATHINFO_EXTENSION));

  // Two-column layout: preview left, metadata right.
  $html = '<div class="drop-files-detail-layout">';

  // Left: preview thumbnail (clickable — opens the file in the browser).
  $html .= '<div class="drop-files-detail-preview">';
  $html .= '<a href="' . check_url($download_url) . '" target="_blank">' . $thumb . '</a>';
  $html .= '</div>';

  // Right: metadata.
  $html .= '<div class="drop-files-detail-meta">';

  $html .= '<div class="drop-files-meta-row">';
  $html .= '<span class="drop-files-meta-label">' . t('Type') . '</span>';
  $html .= '<span class="drop-files-meta-value">' . check_plain($file_type) . '</span>';
  $html .= '</div>';

  $html .= '<div class="drop-files-meta-row">';
  $html .= '<span class="drop-files-meta-label">' . t('Size') . '</span>';
  $html .= '<span class="drop-files-meta-value">' . format_size($file->filesize) . '</span>';
  $html .= '</div>';

  $html .= '<div class="drop-files-meta-row">';
  $html .= '<span class="drop-files-meta-label">' . t('Uploaded') . '</span>';
  $html .= '<span class="drop-files-meta-value">' . format_date($file->timestamp, 'short') . '</span>';
  $html .= '</div>';

  $html .= '<div class="drop-files-meta-row">';
  $html .= '<span class="drop-files-meta-label">' . t('Uploaded by') . '</span>';
  $html .= '<span class="drop-files-meta-value">' . $uploader . '</span>';
  $html .= '</div>';

  $project_names = drop_files_project_names(drop_files_get_item_projects('file', $file->fid));
  $html .= '<div class="drop-files-meta-row">';
  $html .= '<span class="drop-files-meta-label">' . t('Project') . '</span>';
  $html .= '<span class="drop-files-meta-value">' . ($project_names ? check_plain(implode(', ', $project_names)) : t('Everyone')) . '</span>';
  $html .= '</div>';

  if (!empty($tag_html)) {
    $html .= '<div class="drop-files-meta-row">';
    $html .= '<span class="drop-files-meta-label">' . t('Tags') . '</span>';
    $html .= '<span class="drop-files-meta-value">' . $tag_html . '</span>';
    $html .= '</div>';
  }

  $html .= '<div class="drop-files-detail-actions">';
  $pinned = drop_files_get_items_pinned(array((object) array('item_type' => 'file', 'item_id' => $file->fid)));
  $html .= drop_files_pin_button('file', $file->fid, !empty($pinned['file:' . $file->fid]));
  $html .= '<a href="' . check_url($download_url) . '" target="_blank" class="drop-files-open-link">'
    . icon('eye', array('attributes' => array('width' => 16, 'height' => 16)))
    . ' ' . t('Open') . '</a>';
  $html .= '<a href="' . check_url($download_url) . '" download class="drop-files-download-link">'
    . icon('download', array('attributes' => array('width' => 16, 'height' => 16)))
    . ' ' . t('Download') . '</a>';
  if (user_access('upload drop_files')) {
    $html .= l(t('Edit'), 'drop/files/' . $file->fid . '/edit', array('attributes' => array('class' => array('drop-files-action-link'))));
    $html .= l(t('Replace'), 'drop/files/' . $file->fid . '/replace', array('attributes' => array('class' => array('drop-files-action-link'))));
    $html .= l(t('Delete'), 'drop/files/' . $file->fid . '/delete', array('attributes' => array('class' => array('drop-files-action-link', 'drop-files-action-delete'))));
  }
  $html .= '</div>';

  $html .= '</div>'; // .drop-files-detail-meta
  $html .= '</div>'; // .drop-files-detail-layout

  $output['detail'] = array(
    '#markup' => $html,
  );

  return $output;
}

/**
 * Form constructor: replace an existing file.
 *
 * @param object $file
 *   The file object to replace.
 */
function drop_files_replace_form($form, &$form_state, $file) {
  backdrop_set_title(t('Replace @name', array('@name' => $file->filename)), PASS_THROUGH);

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
    l($file->filename, 'drop/files/' . $file->fid . '/view'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');
  $form['#attached']['css'][] = $module_path . '/drop_files.css';

  $form['#file'] = $file;

  // Current file info.
  $form['current'] = array(
    '#markup' => '<div class="drop-files-current-file">'
      . '<strong>' . t('Current file') . '</strong>'
      . check_plain($file->filename) . ' &mdash; '
      . format_size($file->filesize) . ' &mdash; '
      . format_date($file->timestamp, 'short')
      . '</div>',
    '#weight' => -30,
  );

  $config = config('drop_files.settings');
  $extensions = $config->get('allowed_extensions');
  $upload_dir = drop_files_upload_directory();
  if (!$upload_dir) {
    return array('#markup' => t('Private file storage is unavailable. Contact a site administrator.'));
  }

  if (file_uri_scheme($file->uri) !== 'private') {
    return array('#markup' => t('Run the Drop Files database update before replacing this file.'));
  }

  $form['new_file'] = array(
    '#type' => 'managed_file',
    '#title' => t('New file'),
    '#required' => TRUE,
    '#upload_location' => $upload_dir,
    '#upload_validators' => array(
      'file_validate_extensions' => array($extensions),
      'file_validate_size' => array(file_upload_max_size()),
    ),
    '#weight' => -20,
  );

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Replace'),
  );
  $form['actions']['cancel'] = array(
    '#markup' => ' ' . l(t('Cancel'), 'drop/files'),
  );

  return $form;
}

/**
 * Submit handler: replace the file content.
 */
function drop_files_replace_form_submit($form, &$form_state) {
  $old_file = $form['#file'];
  $new_file = file_load($form_state['values']['new_file']);
  if (!_drop_files_valid_upload($new_file) || file_uri_scheme($old_file->uri) !== 'private') {
    backdrop_set_message(t('File upload failed.'), 'error');
    return;
  }

  // Copy new file content over the old file's URI.
  $old_uri = $old_file->uri;
  if (!file_unmanaged_copy($new_file->uri, $old_uri, FILE_EXISTS_REPLACE)) {
    backdrop_set_message(t('File replacement failed.'), 'error');
    return;
  }
  if (module_exists('image')) {
    image_path_flush($old_uri);
  }

  // Update old file's metadata.
  $old_file->filesize = filesize(backdrop_realpath($old_uri));
  $old_file->filemime = $new_file->filemime;
  $old_file->timestamp = REQUEST_TIME;
  file_save($old_file);

  // Remove the temporary new file.
  file_delete($new_file->fid);

  // Regenerate PDF thumbnail if the replacement is a PDF.
  $thumb_uri = drop_files_pdf_thumbnail_uri($old_file->fid);
  if (file_stream_wrapper_valid_scheme('private') && file_exists($thumb_uri)) {
    file_unmanaged_delete($thumb_uri);
  }
  drop_files_generate_pdf_thumbnail($old_file);

  backdrop_set_message(t('File !link has been replaced.', array('!link' => l($old_file->filename, 'drop/files/' . $old_file->fid . '/view'))));
  $form_state['redirect'] = 'drop/files';
}

/**
 * Form constructor: confirm file deletion.
 *
 * @param object $file
 *   The file object to delete.
 */
function drop_files_delete_form($form, &$form_state, $file) {
  $form['#file'] = $file;
  return confirm_form(
    $form,
    t('Delete %name?', array('%name' => $file->filename)),
    'drop/files',
    t('This removes the file from the library. Files still in use elsewhere are kept.'),
    t('Delete'),
    t('Cancel')
  );
}

/**
 * Submit handler: delete a file from the library.
 */
function drop_files_delete_form_submit($form, &$form_state) {
  $file = $form['#file'];

  // Remove file usage tracking, and the file's projects and pins: they
  // belong to the library, even if a ticket keeps the file.
  file_usage_delete($file, 'drop_files', 'library', 1);
  drop_files_delete_item_data('file', $file->fid);

  // Remove PDF thumbnail if it exists.
  $thumb_uri = drop_files_pdf_thumbnail_uri($file->fid);
  if (file_stream_wrapper_valid_scheme('private') && file_exists($thumb_uri)) {
    file_unmanaged_delete($thumb_uri);
  }

  // Keep the managed file while tickets or other entities still use it.
  if (!file_usage_list($file)) {
    file_delete($file->fid);
  }

  backdrop_set_message(t('File %name has been removed from the library.', array('%name' => $file->filename)));
  $form_state['redirect'] = 'drop/files';
}

/**
 * Form constructor: add or edit a link in the library.
 *
 * @param DropFileLink|null $link
 *   The link to edit, or NULL to add one.
 */
function drop_files_link_form($form, &$form_state, $link = NULL) {
  $is_edit = !empty($link->lid);
  if (!$is_edit) {
    $link = entity_create('drop_file_link', array());
  }
  backdrop_set_title($is_edit ? t('Edit @title', array('@title' => $link->title)) : t('Add link'), PASS_THROUGH);

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');
  $form['#attached']['css'][] = $module_path . '/drop_files.css';

  $form['#drop_file_link'] = $link;

  $form['intro'] = array(
    '#markup' => '<p class="drop-files-form-intro">' . t('Add a document kept somewhere else, such as a Google Doc, Sheet or Drive folder. It is listed with the uploaded files and opens in a new tab. People still need access to the document where it is kept.') . '</p>',
    '#weight' => -30,
  );

  $form['url'] = array(
    '#type' => 'url',
    '#title' => t('Web address'),
    '#default_value' => $link->url,
    '#required' => TRUE,
    '#maxlength' => 2048,
    '#attributes' => array('placeholder' => 'https://docs.google.com/document/d/...'),
    '#weight' => -20,
  );

  $form['title'] = array(
    '#type' => 'textfield',
    '#title' => t('Title'),
    '#default_value' => $link->title,
    '#required' => TRUE,
    '#maxlength' => 255,
    '#weight' => -15,
  );

  $tag_names = array();
  if ($is_edit) {
    $tags = drop_files_get_item_tags(array((object) array('item_type' => 'drop_file_link', 'item_id' => $link->lid)));
    $tag_names = isset($tags['drop_file_link:' . $link->lid]) ? $tags['drop_file_link:' . $link->lid] : array();
  }
  $form['tags'] = array(
    '#type' => 'textfield',
    '#title' => t('Tags'),
    '#description' => t('Separate multiple tags with commas.'),
    '#default_value' => implode(', ', $tag_names),
    '#autocomplete_path' => 'taxonomy/autocomplete/field_file_tags',
    '#weight' => -10,
  );

  drop_files_add_project_element($form, 'drop_file_link', $is_edit ? $link->lid : 0, isset($_GET['pid']) ? drop_files_valid_project($_GET['pid']) : 0);

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => $is_edit ? t('Save') : t('Add link'),
    '#button_type' => 'primary',
  );
  $form['actions']['cancel'] = array(
    '#markup' => ' ' . l(t('Cancel'), 'drop/files'),
  );

  return $form;
}

/**
 * Validation handler: only web addresses (http or https) are accepted.
 */
function drop_files_link_form_validate($form, &$form_state) {
  $url = trim($form_state['values']['url']);
  $scheme = strtolower((string) parse_url($url, PHP_URL_SCHEME));
  if ($url !== '' && (!in_array($scheme, array('http', 'https'), TRUE) || !valid_url($url, TRUE))) {
    form_set_error('url', t('Enter a full web address that starts with https://.'));
  }
}

/**
 * Submit handler: save a library link and its tags.
 */
function drop_files_link_form_submit($form, &$form_state) {
  $link = $form['#drop_file_link'];
  $is_new = empty($link->lid);
  $link->title = trim($form_state['values']['title']);
  $link->url = trim($form_state['values']['url']);
  $link->field_file_tags[LANGUAGE_NONE] = drop_files_tag_items(drop_files_split_tags($form_state['values']['tags']));
  $link->save();
  drop_files_save_project_element($form, $form_state, 'drop_file_link', $link->lid);

  $message = $is_new ? t('Link %title added.', array('%title' => $link->title)) : t('Link %title updated.', array('%title' => $link->title));
  backdrop_set_message($message);
  $form_state['redirect'] = 'drop/files';
}

/**
 * Form constructor: confirm deleting a library link.
 *
 * @param DropFileLink $link
 *   The link to delete.
 */
function drop_files_link_delete_form($form, &$form_state, $link) {
  $form['#drop_file_link'] = $link;
  return confirm_form(
    $form,
    t('Delete %title?', array('%title' => $link->title)),
    'drop/files',
    t('This removes the link from the library. The document itself is not changed.'),
    t('Delete'),
    t('Cancel')
  );
}

/**
 * Submit handler: delete a library link.
 */
function drop_files_link_delete_form_submit($form, &$form_state) {
  $link = $form['#drop_file_link'];
  $link->delete();
  backdrop_set_message(t('Link %title has been removed from the library.', array('%title' => $link->title)));
  $form_state['redirect'] = 'drop/files';
}

/**
 * Page callback: sends people on to a link's address.
 *
 * @param DropFileLink $link
 *   The link.
 */
function drop_files_link_redirect($link) {
  backdrop_goto($link->url, array('external' => TRUE));
}

/**
 * Form constructor: Drop Files settings.
 */
function drop_files_settings_form($form, &$form_state) {
  backdrop_set_title(t('Settings'));

  backdrop_set_breadcrumb(array(
    l(t('Home'), '<front>'),
    l(t('Drop Suite'), 'drop'),
    l(drop_files_display_name(), 'drop/files'),
  ));

  $module_path = backdrop_get_path('module', 'drop_files');
  $form['#attached']['css'][] = $module_path . '/drop_files.css';

  $config = config('drop_files.settings');
  $form['#config'] = 'drop_files.settings';

  // Display settings.
  $form['display'] = array(
    '#type' => 'fieldset',
    '#title' => t('Display'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['display']['display_name'] = array(
    '#type' => 'select',
    '#title' => t('Display name'),
    '#description' => t('Choose how this module appears in navigation and headings.'),
    '#options' => array(
      'Files' => t('Files'),
      'Documents' => t('Documents'),
      'Resources' => t('Resources'),
      'Library' => t('Library'),
    ),
    '#default_value' => $config->get('display_name'),
  );

  // Upload settings.
  $form['uploads'] = array(
    '#type' => 'fieldset',
    '#title' => t('Uploads'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
  );
  $form['uploads']['allowed_extensions'] = array(
    '#type' => 'textfield',
    '#title' => t('Allowed file extensions'),
    '#description' => t('Separate extensions with a space, e.g. "pdf doc docx xls xlsx png jpg".'),
    '#default_value' => $config->get('allowed_extensions'),
  );
  $form['uploads']['upload_directory'] = array(
    '#type' => 'textfield',
    '#title' => t('Upload directory'),
    '#description' => t('Subdirectory within the private files directory, for example drop_files.'),
    '#default_value' => $config->get('upload_directory'),
  );

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Save settings'),
  );

  return $form;
}

/**
 * Validates the library directory setting.
 */
function drop_files_settings_form_validate($form, &$form_state) {
  if (!drop_files_valid_directory($form_state['values']['upload_directory'])) {
    form_set_error('upload_directory', t('Enter a relative upload directory such as drop_files.'));
  }
}

/**
 * Submit handler: save Drop Files settings.
 */
function drop_files_settings_form_submit($form, &$form_state) {
  $config = config('drop_files.settings');
  $config->set('display_name', $form_state['values']['display_name']);
  $config->set('allowed_extensions', $form_state['values']['allowed_extensions']);
  $config->set('upload_directory', $form_state['values']['upload_directory']);
  $config->save();

  backdrop_set_message(t('Settings saved.'));
  $form_state['redirect'] = 'drop/files';
}

// ---------------------------------------------------------------------------
// AJAX upload handler
// ---------------------------------------------------------------------------

/**
 * AJAX callback: handles drag-and-drop file uploads.
 *
 * Expects a POST with a 'file' field and a 'token' query parameter.
 * Returns JSON: {ok: true, filename: '...'} or {error: '...'}.
 */
function drop_files_ajax_upload() {
  // Verify CSRF token.
  if (empty($_GET['token']) || !backdrop_valid_token($_GET['token'], 'drop_files_ajax_upload')) {
    watchdog('drop_files', 'AJAX upload rejected: invalid CSRF token.', array(), WATCHDOG_WARNING);
    backdrop_json_output(array('error' => t('Invalid token.')));
    backdrop_exit();
  }

  if (empty($_FILES['file'])) {
    watchdog('drop_files', 'AJAX upload failed: no file in request.', array(), WATCHDOG_WARNING);
    backdrop_json_output(array('error' => t('No file received.')));
    backdrop_exit();
  }

  $upload = $_FILES['file'];
  if ($upload['error'] !== UPLOAD_ERR_OK) {
    $error_map = array(
      UPLOAD_ERR_INI_SIZE   => 'exceeds upload_max_filesize',
      UPLOAD_ERR_FORM_SIZE  => 'exceeds MAX_FILE_SIZE',
      UPLOAD_ERR_PARTIAL    => 'partially uploaded',
      UPLOAD_ERR_NO_FILE    => 'no file sent',
      UPLOAD_ERR_NO_TMP_DIR => 'missing temp directory',
      UPLOAD_ERR_CANT_WRITE => 'failed to write to disk',
      UPLOAD_ERR_EXTENSION  => 'blocked by PHP extension',
    );
    $reason = isset($error_map[$upload['error']]) ? $error_map[$upload['error']] : 'code ' . $upload['error'];
    watchdog('drop_files', 'AJAX upload failed for %name: @reason', array(
      '%name' => $upload['name'],
      '@reason' => $reason,
    ), WATCHDOG_ERROR);
    backdrop_json_output(array('error' => t('Upload error: @reason', array('@reason' => $reason))));
    backdrop_exit();
  }

  // Validate file extension.
  $config = config('drop_files.settings');
  $allowed = $config->get('allowed_extensions');
  $ext = strtolower(pathinfo($upload['name'], PATHINFO_EXTENSION));
  $allowed_list = array_filter(array_map('trim', explode(' ', $allowed)));
  if (!empty($allowed_list) && !in_array($ext, $allowed_list)) {
    watchdog('drop_files', 'AJAX upload rejected %name: extension .@ext not allowed.', array(
      '%name' => $upload['name'],
      '@ext' => $ext,
    ), WATCHDOG_WARNING);
    backdrop_json_output(array('error' => t('File type .@ext is not allowed.', array('@ext' => $ext))));
    backdrop_exit();
  }

  // Save the file via Backdrop's managed file API.
  // Backdrop's file_save_upload() expects $_FILES['files']['name'][$key], not
  // the flat $_FILES['file'] structure that XHR FormData produces. Restructure.
  if (!isset($_FILES['files'])) {
    $_FILES['files'] = array(
      'name' => array(),
      'type' => array(),
      'tmp_name' => array(),
      'error' => array(),
      'size' => array(),
    );
  }
  $_FILES['files']['name']['file'] = $upload['name'];
  $_FILES['files']['type']['file'] = $upload['type'];
  $_FILES['files']['tmp_name']['file'] = $upload['tmp_name'];
  $_FILES['files']['error']['file'] = $upload['error'];
  $_FILES['files']['size']['file'] = $upload['size'];

  $upload_dir = drop_files_upload_directory();
  if (!$upload_dir) {
    backdrop_json_output(array('error' => t('Private file storage is unavailable. Contact a site administrator.')));
    backdrop_exit();
  }

  $file = file_save_upload('file', array(
    'file_validate_extensions' => array($allowed),
    'file_validate_size' => array(file_upload_max_size()),
  ), $upload_dir, FILE_EXISTS_RENAME);

  if (!$file) {
    watchdog('drop_files', 'AJAX upload failed: file_save_upload returned FALSE for %name.', array(
      '%name' => $upload['name'],
    ), WATCHDOG_ERROR);
    backdrop_json_output(array('error' => t('File could not be saved.')));
    backdrop_exit();
  }

  // Make permanent and register with the library.
  $file->status = FILE_STATUS_PERMANENT;
  file_save($file);
  file_usage_add($file, 'drop_files', 'library', 1);

  // Uploads made while the library is filtered to a project go to it.
  $pid = isset($_GET['pid']) ? drop_files_valid_project($_GET['pid']) : 0;
  if ($pid) {
    drop_files_set_item_projects('file', $file->fid, array($pid));
  }

  // Generate PDF thumbnail if applicable.
  drop_files_generate_pdf_thumbnail($file);

  watchdog('drop_files', 'File %name uploaded via drag-and-drop (@size).', array(
    '%name' => $file->filename,
    '@size' => format_size($file->filesize),
  ), WATCHDOG_INFO);

  backdrop_json_output(array('ok' => TRUE, 'filename' => $file->filename));
  backdrop_exit();
}

/**
 * Autocomplete callback: search library files by filename.
 *
 * Returns JSON keyed by "filename [fid:N]" for autocomplete matching.
 *
 * @param string $string
 *   The partial filename to search for.
 */
function drop_files_autocomplete($string = '') {
  $matches = array();

  if (strlen($string) < 2) {
    backdrop_json_output($matches);
    return;
  }

  $query = db_select('file_managed', 'f')
    ->fields('f', array('fid', 'filename', 'filesize', 'filemime'))
    ->condition('f.status', 1)
    ->condition('f.filename', '%' . db_like($string) . '%', 'LIKE');
  $query->innerJoin('file_usage', 'fu', 'fu.fid = f.fid AND fu.module = :mod AND fu.type = :type', array(':mod' => 'drop_files', ':type' => 'library'));
  $query->orderBy('f.filename');
  $query->range(0, 10);

  $results = $query->execute()->fetchAll();
  foreach ($results as $file) {
    $key = check_plain($file->filename) . ' [fid:' . $file->fid . ']';
    $matches[$key] = check_plain($file->filename) . ' (' . format_size($file->filesize) . ')';
  }

  backdrop_json_output($matches);
}

