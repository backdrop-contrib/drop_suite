<?php
/**
 * @file
 * Help items for Drop Files, for the optional Drop Help module.
 */

/**
 * Returns Drop Files' help items (see hook_drop_help_info()).
 *
 * @return array
 *   Help items keyed by id.
 */
function _drop_files_help_items() {
  $items['drop_files.library'] = array(
    'type' => 'page',
    'title' => t('Files'),
    'text' => t('Files uploaded here and links to documents kept elsewhere, such as Google Docs, in one list. Links open in a new tab, so people still need access where the document is kept. Use the pin on any item to keep it in My files on your dashboard; filter by project to see one team\'s files.'),
    'paths' => array('drop/files'),
    'permission' => 'access drop_files',
  );
  $items['drop_files.upload'] = array(
    'type' => 'page',
    'title' => t('Upload a file'),
    'text' => t('Files are stored privately: only people who can see the library can open them. Give a file a project if it mostly matters to one team; leave it as Everyone otherwise.'),
    'paths' => array('drop/files/upload'),
    'permission' => 'upload drop_files',
  );
  $items['drop_files.link'] = array(
    'type' => 'page',
    'title' => t('Links'),
    'text' => t('Paste the address of a Google Doc, Sheet, Slides, Drive folder or any web page. Nothing is copied: the link opens the document where it is kept, and Google documents are recognised by their address and get their own icon.'),
    'paths' => array('drop/files/link/add', 'drop/files/link/*/edit'),
    'permission' => 'upload drop_files',
  );
  $items['drop_files.project'] = array(
    'type' => 'item',
    'text' => t('Everyone means the whole organisation: the file shows in everyone\'s New files. With a project, it shows there only for that project\'s team, and it is still in the library for all.'),
    'form' => array(
      'form_id' => array('drop_files_upload_form', 'drop_files_edit_form', 'drop_files_link_form'),
      'element' => 'pid',
    ),
  );
  $items['drop_files.url'] = array(
    'type' => 'item',
    'text' => t('Copy the address from the browser while the document is open, or use Share > Copy link in Google.'),
    'form' => array(
      'form_id' => 'drop_files_link_form',
      'element' => 'url',
    ),
  );
  return $items;
}
