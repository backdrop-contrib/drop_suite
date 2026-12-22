<?php
/**
 * @file
 * Hooks provided by Drop Files.
 */

/**
 * Returns the projects whose files a person's feeds leave out.
 *
 * Feeds such as the "New files" dashboard block always list items for
 * everyone (no project). An item with projects is left out only when every
 * one of its projects is hidden from the person. This is focus, not privacy:
 * the library still lists every item. Drop Teams returns other teams'
 * projects here while teams are turned on.
 *
 * @param object $account
 *   The person viewing the feed.
 *
 * @return int[]
 *   Project IDs ({drop_project}.pid) to leave out; an empty array leaves out
 *   nothing.
 */
function hook_drop_files_hidden_projects($account) {
  return mymodule_projects_without($account);
}
