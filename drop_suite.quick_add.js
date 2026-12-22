/**
 * @file
 * Closes the Add and account menus in the Drop nav on outside click and Escape.
 *
 * The menu is a details element and works without this; the script only
 * tidies up after it.
 */
(function ($) {
  'use strict';

  Backdrop.behaviors.dropQuickAdd = {
    attach: function (context) {
      $('.drop-quickadd', context).once('drop-quickadd').each(function () {
        var $menu = $(this);
        $(document).on('click.dropQuickAdd', function (event) {
          if (!$menu[0].contains(event.target)) {
            $menu.removeAttr('open');
          }
        });
        // An entry that opens a modal leaves the page as it is: close the
        // menu behind it.
        $menu.on('click', 'a.use-ajax', function () {
          $menu.removeAttr('open');
        });
        $menu.on('keydown', function (event) {
          if (event.which === 27 && $menu.attr('open')) {
            $menu.removeAttr('open');
            $menu.find('summary').focus();
          }
        });
      });
    }
  };
})(jQuery);
