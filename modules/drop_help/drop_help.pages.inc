<?php
/**
 * @file
 * Page callbacks for Drop Help.
 */

/**
 * Page callback: saves whether a help panel is open or collapsed.
 *
 * Called by drop_help.js (answers JSON) and by the "Got it" link when
 * JavaScript is off (redirects back). Needs a valid token. The state is kept
 * per person in their account data, as a fingerprint of the panel's text, so
 * a panel whose text changes opens again.
 *
 * Query: h (fingerprint), token, state ('collapsed' or 'open'), destination
 * (optional, for the no-JavaScript link).
 *
 * @param string $id
 *   The help item id.
 */
function drop_help_panel_state_page($id) {
  global $user;

  $items = drop_help_items();
  $token = isset($_GET['token']) ? $_GET['token'] : '';
  $hash = isset($_GET['h']) ? preg_replace('/[^a-f0-9]/', '', $_GET['h']) : '';
  $state = (isset($_GET['state']) && $_GET['state'] === 'open') ? 'open' : 'collapsed';
  $ok = $user->uid
    && isset($items[$id])
    && $hash !== ''
    && backdrop_valid_token($token, 'drop_help');

  if ($ok) {
    $account = user_load($user->uid);
    if (!isset($account->data) || !is_array($account->data)) {
      $account->data = array();
    }
    if ($state === 'collapsed') {
      $account->data['drop_help']['collapsed'][$id] = $hash;
    }
    else {
      unset($account->data['drop_help']['collapsed'][$id]);
    }
    $account->save();
  }

  if (isset($_GET['destination'])) {
    backdrop_goto($_GET['destination']);
  }
  backdrop_json_output(array('saved' => (bool) $ok));
  backdrop_exit();
}
