/**
 * @file
 * Pin buttons for the file library: switch in place without reloading.
 */
(function ($) {
  'use strict';

  Backdrop.behaviors.dropFilesPin = {
    attach: function (context) {
      var settings = Backdrop.settings.dropFilesPin || {};
      $(context).find('a.drop-files-pin').once('drop-files-pin').on('click', function (event) {
        event.preventDefault();
        var $button = $(this);
        if ($button.hasClass('is-busy')) {
          return;
        }
        $button.addClass('is-busy');
        var url = $button.attr('href');
        url += (url.indexOf('?') === -1 ? '?' : '&') + 'js=1';
        $.ajax({
          url: url,
          type: 'POST',
          dataType: 'json'
        }).done(function (data) {
          var item = $button.attr('data-drop-files-item');
          // Every button for this item on the page (list, grid, block).
          $('a.drop-files-pin[data-drop-files-item="' + item + '"]').each(function () {
            var $each = $(this);
            var label = data.pinned ? settings.unpinLabel : settings.pinLabel;
            $each.toggleClass('is-pinned', data.pinned)
              .attr('aria-pressed', data.pinned ? 'true' : 'false')
              .attr('title', label)
              .html((data.pinned ? settings.unpinIcon : settings.pinIcon) + '<span class="element-invisible">' + Backdrop.checkPlain(label) + '</span>');
            // In My files an unpinned item leaves the list.
            var $list = $each.closest('.drop-files-mini-list--pinned');
            if ($list.length && !data.pinned) {
              $each.closest('li').remove();
              if (!$list.children('li').length) {
                $list.replaceWith($('<p class="drop-files-block-empty"></p>').text($list.attr('data-empty')));
              }
            }
          });
        }).fail(function () {
          // Fall back to the plain link, which pins and comes back.
          window.location.href = $button.attr('href');
        }).always(function () {
          $button.removeClass('is-busy');
        });
      });
    }
  };

})(jQuery);
