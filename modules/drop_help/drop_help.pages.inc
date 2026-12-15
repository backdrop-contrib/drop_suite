<?php
/**
 * @file
 * Page callbacks for Drop Help.
 */

/**
 * Page callback: saves whether a help panel is open, collapsed or hidden.
 *
 * Called by drop_help.js (answers JSON) and by the "Don't show again" link
 * when JavaScript is off (redirects back). Needs a valid token. The state is
 * kept per person in their account data. A collapsed panel is saved as a
 * fingerprint of its text, so it opens again when the text changes; a hidden
 * one stays hidden until the person brings panels back from their account.
 *
 * Query: h (fingerprint), token, state ('collapsed', 'open', 'hidden' or
 * 'show', which brings a hidden panel back),
 * destination (optional, for the no-JavaScript link).
 *
 * @param string $id
 *   The help item id.
 */
function drop_help_panel_state_page($id) {
  global $user;

  $items = drop_help_items();
  $token = isset($_GET['token']) ? $_GET['token'] : '';
  $hash = isset($_GET['h']) ? preg_replace('/[^a-f0-9]/', '', $_GET['h']) : '';
  $state = (isset($_GET['state']) && in_array($_GET['state'], array('open', 'hidden', 'show'), TRUE)) ? $_GET['state'] : 'collapsed';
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
    elseif ($state === 'hidden') {
      $account->data['drop_help']['hidden'][$id] = TRUE;
    }
    elseif ($state === 'show') {
      // From the "?" by the page title: bring a hidden panel back, open.
      unset($account->data['drop_help']['hidden'][$id], $account->data['drop_help']['collapsed'][$id]);
    }
    else {
      unset($account->data['drop_help']['collapsed'][$id]);
    }
    $account->save();
  }

  if (isset($_GET['destination'])) {
    if ($ok && $state === 'hidden') {
      backdrop_set_message(drop_help_hidden_message());
    }
    backdrop_goto($_GET['destination']);
  }
  backdrop_json_output(array('saved' => (bool) $ok));
  backdrop_exit();
}

