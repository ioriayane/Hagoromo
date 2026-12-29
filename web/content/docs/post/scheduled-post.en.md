---
title: Scheduled posts
weight: 30
---

# Scheduled posts

You can schedule a post to be published at a specified date and time with [Chronosky](https://chronosky.app/). Chronosky publishes the scheduled post to Bluesky at that time, even if Hagoromo is not running.

## Before you start

To use scheduled posts, all of the following are required.

- The account is logged in with OAuth (accounts logged in with an app password cannot be used)
- The account is registered with [Chronosky](https://chronosky.app/) in your browser
- You have logged in again with a version of Hagoromo that supports scheduled posts

Accounts that were logged in with OAuth before scheduled posts were added do not have permission to use Chronosky, so you need to log in again.

1. Press the `Account` button in the sidebar to open the account management dialog.
2. Select the account to log in again.
3. Log in in your browser from the dialog that appears.

## Schedule a post

1. In the post dialog, input the text, images, link card, and so on as you would for a normal post.
2. Press the `Schedule post` button (clock icon) at the bottom of the dialog.
3. In the popup, select the date from the calendar and set the time. Minutes are selected in 5-minute steps.
4. Press the `SET` button. The scheduled date and time appear next to the `Schedule post` button, and the `POST` button changes to the `SCHEDULE` button.
5. Press the `SCHEDULE` button.

When the post has been scheduled, a message shows the scheduled date and time.

To cancel scheduling and post normally, press the `CLEAR` button in the popup.

The popup shows your Chronosky plan, the number of scheduled posts, and the number of posts this month, with their limits. If you have reached a limit or selected a date and time that cannot be scheduled, the popup shows the reason and the `SET` button is disabled.

### Limitations

- The scheduled time must be at least 5 minutes from now. How many days ahead you can schedule depends on your Chronosky plan.
- Polls cannot be scheduled.
- Long posts over 300 characters cannot be scheduled.
- When there are many images, the post is split into a thread in the same way as a normal post. The number of images per post and the number of posts in a thread are limited by your Chronosky plan.
- The image of a link card is fetched by Chronosky when the post is published.

## Check scheduled posts

You can check your scheduled posts in the `Scheduled posts` dialog. Open the dialog in one of the following ways.

- Press the `Scheduled posts` button (clock icon) in the sidebar
- Press the `SCHEDULED POSTS` button in the scheduling popup of the post dialog

Select an account at the top of the dialog, and switch the posts to display with the tabs.

- `Scheduled`: posts that have not been published yet
- `Failed`: posts that failed to be published (the reason is also displayed)
- `Posted`: posts that have been published

### Edit a scheduled post

1. On the `Scheduled` tab, press the `Edit` button of the post to edit.
2. Change the text and the scheduled date and time.
3. Press the `SAVE` button.

Posts cannot be edited within 2 minutes of the scheduled time. Only the text and the scheduled date and time can be edited. To change images, link cards, and so on, delete the scheduled post and schedule it again. For a post split into a thread, only the first post can be edited.

### Delete a scheduled post

1. On the `Scheduled` tab, press the `Delete` button of the post to delete.
2. Press the `DELETE` button in the confirmation dialog.

Deleted scheduled posts are not published.
