<?php
/**
 * @file
 * Hooks provided by Drop Dashboard for Bulletin integrations.
 */

/**
 * Returns the project audiences accessible to an account.
 *
 * The account may see a project bulletin when at least one of its audiences
 * matches. The same list controls the projects they may choose when posting.
 *
 * @param User $account
 *   The account being checked.
 *
 * @return int[]|null
 *   Accessible project IDs, or NULL to leave access unrestricted.
 */
function hook_drop_bulletin_projects($account) {
  return NULL;
}

/**
 * Indicates whether to offer Slack delivery on the bulletin form.
 *
 * @return bool
 *   TRUE when the site's Slack connection is configured.
 */
function hook_drop_bulletin_slack_available() {
  return FALSE;
}

/**
 * Reacts to the first publication of a bulletin.
 *
 * This hook runs inside the node save transaction. Queue external deliveries
 * here so no message is sent if the save fails.
 *
 * @param Node $node
 *   The published bulletin. bulletin_send_slack indicates the author's choice.
 */
function hook_drop_bulletin_publish($node) {
  if (!empty($node->bulletin_send_slack)) {
    drop_dashboard_bulletin_queue($node, 'slack');
  }
}

/**
 * Delivers a Slack notification to one eligible account.
 *
 * @param Node $node
 *   The bulletin.
 * @param User $account
 *   The recipient.
 * @param string $link
 *   The absolute URL of the bulletin.
 */
function hook_drop_bulletin_deliver_slack($node, $account, $link) {
  // Send a direct message using the recipient's configured Slack account.
}
