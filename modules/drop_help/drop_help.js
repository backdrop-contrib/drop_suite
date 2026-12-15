/**
 * @file
 * Drop Help: page panel state and "?" icon popovers.
 */
(function ($) {

  'use strict';

  /**
   * Saves a panel's open or collapsed state.
   */
  function saveState($panel, state) {
    var url = $panel.attr('data-drop-help-url');
    if (!url) {
      return;
    }
    $.get(url + (url.indexOf('?') === -1 ? '?' : '&') + 'state=' + state);
  }

  /**
   * Closes every open "?" popover except the one given.
   */
  function closeTips($except) {
    $('.drop-help-icon[aria-expanded="true"]').not($except).each(function () {
      $(this).attr('aria-expanded', 'false');
      $('#' + $(this).attr('aria-controls')).prop('hidden', true);
    });
  }

  /**
   * Opens or closes the popover for one icon.
   */
  function toggleTip($icon) {
    var open = $icon.attr('aria-expanded') !== 'true';
    closeTips($icon);
    $icon.attr('aria-expanded', open ? 'true' : 'false');
    $('#' + $icon.attr('aria-controls')).prop('hidden', !open);
  }

  Backdrop.behaviors.dropHelpPanels = {
    attach: function (context) {
      $('.drop-help-panel', context).once('drop-help').each(function () {
        var $panel = $(this);

        // Save when the person opens or closes the panel. Some browsers fire
        // "toggle" on page load, so only save a real change.
        var last = $panel.prop('open');
        $panel.on('toggle', function () {
          var now = $panel.prop('open');
          if (now !== last) {
            last = now;
            saveState($panel, now ? 'open' : 'collapsed');
          }
        });

        // "Don't show again" saves in place instead of reloading the page,
        // then replaces the panel with a note on how to bring it back.
        $panel.find('.drop-help-hide').on('click', function (event) {
          event.preventDefault();
          $panel.off('toggle');
          saveState($panel, 'hidden');
          var note = Backdrop.settings.dropHelp && Backdrop.settings.dropHelp.hiddenNote;
          if (note) {
            $panel.replaceWith($('<p class="drop-help-hidden-note" role="status"></p>').html(note));
          }
          else {
            $panel.remove();
          }
        });
      });
    }
  };

  Backdrop.behaviors.dropHelpIcons = {
    attach: function (context) {
      $('.drop-help-icon', context).once('drop-help').each(function () {
        var $icon = $(this);
        // The title is only the no-JavaScript fallback; the popover replaces it.
        $icon.removeAttr('title');

        $icon.on('click', function (event) {
          event.preventDefault();
          event.stopPropagation();
          toggleTip($icon);
        });
        $icon.on('keydown', function (event) {
          if (event.which === 13 || event.which === 32) {
            event.preventDefault();
            toggleTip($icon);
          }
        });
      });

      // Clicks inside a popover (for example on its link) stay open.
      $('.drop-help-tip', context).once('drop-help').on('click', function (event) {
        event.stopPropagation();
      });
    }
  };

  // Outside click and Escape close any open popover.
  $(document).on('click.dropHelp', function () {
    closeTips($());
  });
  $(document).on('keydown.dropHelp', function (event) {
    if (event.which === 27) {
      closeTips($());
    }
  });

})(jQuery);
