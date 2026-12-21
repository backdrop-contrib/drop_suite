<?php
/**
 * @file
 * Settings form for Drop Help.
 */

/**
 * Form builder: Drop Help settings.
 */
function drop_help_settings_form($form, &$form_state) {
  $config = config('drop_help.settings');

  $form['#config'] = 'drop_help.settings';

  $form['display'] = array(
    '#type' => 'fieldset',
    '#title' => t('What to show'),
    '#description' => t('Turn parts of the help off for everyone. People can also bring back panels they collapsed from their own account page.'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
    '#weight' => 10,
  );
  $form['display']['panels_enabled'] = array(
    '#type' => 'checkbox',
    '#title' => t('Show "About this page" panels'),
    '#default_value' => $config->get('panels_enabled'),
  );
  $form['display']['icons_enabled'] = array(
    '#type' => 'checkbox',
    '#title' => t('Show "?" icons'),
    '#default_value' => $config->get('icons_enabled'),
  );

  $form['guide'] = array(
    '#type' => 'fieldset',
    '#title' => t('Guide'),
    '#collapsible' => TRUE,
    '#collapsed' => TRUE,
    '#weight' => 20,
  );
  if (module_exists('drop_docs')) {
    $bid = (int) $config->get('guide_book');
    $guide_pages = $config->get('guide_pages');
    $guide_pages = is_array($guide_pages) ? $guide_pages : array();
    $missing = 0;
    foreach (array_keys(drop_help_guide_pages()) as $guide_id) {
      if (empty($guide_pages[$guide_id]) || !node_load((int) $guide_pages[$guide_id])) {
        $missing++;
      }
    }
    $form['guide']['intro'] = array(
      '#markup' => '<p>' . t('The guide is a book in Drop Docs. Edit its pages to fit how your organisation works; your changes are never overwritten.') . '</p>'
        . ($bid && node_load($bid) ? '<p>' . l(t('Open the guide'), 'node/' . $bid) . '</p>' : ''),
    );
    $form['guide']['status'] = array(
      '#markup' => '<p>' . format_plural($missing, '1 guide page has not been created yet.', '@count guide pages have not been created yet.') . '</p>',
      '#access' => $missing > 0,
    );
    $form['guide']['create'] = array(
      '#type' => 'submit',
      '#value' => t('Create missing guide pages'),
      '#submit' => array('drop_help_settings_create_guide_submit'),
    );
  }
  else {
    $form['guide']['intro'] = array(
      '#markup' => '<p>' . t('Enable Drop Docs to get a guide with longer explanations. Panels and icons work without it.') . '</p>',
    );
  }

  $form['actions'] = array('#type' => 'actions', '#weight' => 99);
  $form['actions']['submit'] = array(
    '#type' => 'submit',
    '#value' => t('Save settings'),
  );
  $form['#submit'][] = 'drop_help_settings_form_submit';
  return $form;
}

/**
 * Submit handler: saves the on/off settings.
 */
function drop_help_settings_form_submit($form, &$form_state) {
  $config = config('drop_help.settings');
  $config->set('panels_enabled', !empty($form_state['values']['panels_enabled']));
  $config->set('icons_enabled', !empty($form_state['values']['icons_enabled']));
  $config->save();
  backdrop_set_message(t('Settings saved.'));
}

/**
 * Submit handler: creates the guide pages that are missing.
 */
function drop_help_settings_create_guide_submit($form, &$form_state) {
  $result = drop_help_guide_ensure();
  if ($result['created']) {
    backdrop_set_message(format_plural($result['created'], 'Created 1 guide page.', 'Created @count guide pages.'));
  }
  else {
    backdrop_set_message(t('No guide pages were missing.'));
  }
  $form_state['redirect'] = 'drop/help/settings';
}
