<?php
/**
 * @file
 * Entity classes for Drop Files: DropFileLink.
 */

/**
 * Entity class for a link in the file library.
 *
 * A link points to a document kept somewhere else, such as a Google Doc or a
 * Drive folder. It sits in the library next to uploaded files, with its own
 * title and tags; nothing is fetched from the address.
 */
class DropFileLink extends Entity {
  public $lid;
  public $uid     = 0;
  public $title   = '';
  public $url     = '';
  public $kind    = 'link';
  public $created = 0;
  public $changed = 0;

  /**
   * {@inheritdoc}
   */
  public function id() {
    return $this->lid;
  }

  /**
   * {@inheritdoc}
   */
  public function entityType() {
    return 'drop_file_link';
  }

  /**
   * {@inheritdoc}
   */
  public function bundle() {
    return 'drop_file_link';
  }

  /**
   * {@inheritdoc}
   */
  protected function defaultLabel() {
    return $this->title;
  }

  /**
   * {@inheritdoc}
   */
  public function uri() {
    return array('path' => 'drop/files/link/' . $this->lid, 'options' => array());
  }

  /**
   * {@inheritdoc}
   */
  protected function defaultUri() {
    return $this->uri();
  }
}

/**
 * Controller for DropFileLink entities.
 */
class DropFileLinkController extends EntityPlusController {

  /**
   * {@inheritdoc}
   *
   * Fills in dates and the author, and works out the kind of document from
   * the address every time, so an edited address gets the right icon.
   */
  public function save($entity, ?DatabaseTransaction $transaction = NULL) {
    global $user;
    if (empty($entity->created)) {
      $entity->created = REQUEST_TIME;
    }
    $entity->changed = REQUEST_TIME;
    if (empty($entity->uid)) {
      $entity->uid = $user->uid;
    }
    $entity->url = trim($entity->url);
    $info = drop_files_link_info($entity->url);
    $entity->kind = $info['type'];
    return parent::save($entity, $transaction);
  }

  /**
   * {@inheritdoc}
   *
   * Removes the links' project assignments and pins as well.
   */
  public function delete($ids, ?DatabaseTransaction $transaction = NULL) {
    $result = parent::delete($ids, $transaction);
    foreach ($ids as $id) {
      drop_files_delete_item_data('drop_file_link', $id);
    }
    return $result;
  }

}
