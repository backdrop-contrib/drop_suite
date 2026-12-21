<?php
/**
 * @file
 * Help items and guide pages for Drop CRM, for the optional Drop Help module.
 */

/**
 * Returns Drop CRM's help items (see hook_drop_help_info()).
 *
 * @return array
 *   Help items keyed by id.
 */
function _drop_crm_help_items() {
  $items['drop_crm.people'] = array(
    'type' => 'page',
    'title' => t('People'),
    'text' => t('The people you work with. "Last contacted" is the date of their most recent completed activity: sort by "Longest without contact" to see who you haven\'t been in touch with for a while. Log an activity after each call, email or meeting to keep it accurate. Use the Add button to the right of the tabs to add a person.'),
    'paths' => array('drop/crm/people'),
    'guide' => 'crm-contacts',
  );
  $items['drop_crm.contacts'] = array(
    'type' => 'page',
    'title' => t('Contacts'),
    'text' => t('Contacts are people, organizations and households. Open one to see its details, contact methods and activity history. Use the Add button to the right of the tabs to create a new one.'),
    'paths' => array('drop/crm/organizations', 'drop/crm/households'),
    'guide' => 'crm-contacts',
  );
  $items['drop_crm.todo'] = array(
    'type' => 'page',
    'title' => t('To Do'),
    'text' => t('Activities that are planned but not done yet, soonest due date first. Mark an activity done when it is finished and it moves into the contact\'s history.'),
    'paths' => array('drop/crm/todo'),
    'guide' => 'crm-activities',
  );
  $items['drop_crm.duplicates'] = array(
    'type' => 'page',
    'title' => t('Possible duplicates'),
    'text' => t('Contacts that share an email address and may be the same person. Compare two side by side before merging: the contact you do not keep is deleted.'),
    'paths' => array('drop/crm/duplicates'),
    'guide' => 'crm-duplicates',
    'permission' => 'administer crm',
  );
  $items['drop_crm.contact_type'] = array(
    'type' => 'item',
    'text' => t('The kind of relationship you have with this contact. The list of types can be changed by a Site Architect.'),
    'form' => array(
      'form_id' => 'crm_contact_form',
      'element' => 'field_contact_type',
    ),
    'guide' => 'crm-contacts',
  );
  $items['drop_crm.rating'] = array(
    'type' => 'item',
    'text' => t('Your own rating from one to five stars. It is not calculated, so use it however suits your organisation.'),
    'form' => array(
      'form_id' => 'crm_contact_form',
      'element' => 'field_crm_rating',
    ),
  );
  return $items;
}

/**
 * Returns Drop CRM's guide pages (see hook_drop_help_guide_info()).
 *
 * @return array
 *   Guide pages keyed by id.
 */
function _drop_crm_help_guide_pages() {
  $pages['crm'] = array(
    'title' => t('Drop CRM'),
    'body' => 'help/crm.html',
    'weight' => 10,
  );
  $pages['crm-contacts'] = array(
    'title' => t('Contacts'),
    'body' => 'help/crm-contacts.html',
    'parent' => 'crm',
    'weight' => 1,
  );
  $pages['crm-activities'] = array(
    'title' => t('Activities and the To Do list'),
    'body' => 'help/crm-activities.html',
    'parent' => 'crm',
    'weight' => 2,
  );
  $pages['crm-duplicates'] = array(
    'title' => t('Duplicates and merging'),
    'body' => 'help/crm-duplicates.html',
    'parent' => 'crm',
    'weight' => 3,
  );
  return $pages;
}
