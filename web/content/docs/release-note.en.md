---
title: Release note
weight: 9999
description: This is a multi-column Bluesky client.
---

# Release note

## 2026

- Add
  - Add a warning for scheduled posts when Chronosky's scheduler is not authorized or its authorization expires before the scheduled time (shown when setting the scheduled time, after scheduling, and in the scheduled post list, with a button to open the authorization page)

### v0.71.1 - 2026/12/30

- Fix
  - Fix an issue where a post dialog behind another post dialog could not be operated by clicking it when multiple post dialogs were open

### v0.71.0 - 2026/12/29

- Add
  - Add the ability to schedule posts with Chronosky (OAuth accounts only; requires registering with Chronosky and logging in again in Hagoromo)
  - Add the ability to list scheduled posts, edit their text and scheduled time, and delete them
- Update
  - Change the name and condition of columns using a realtime feed when you edit and save that realtime feed
  - Delete the columns using a realtime feed when you delete that realtime feed (a confirmation dialog is displayed before deleting)
  - Update the original realtime feed instead of adding a new one when you save it with a different name
  - Prevent saving a realtime feed with the same name as another realtime feed or a preset feed
  - Match the condition of the realtime feed columns already added to the condition of the realtime feed with the same name at the first launch after updating

### v0.70.0 - 2026/12/21

- Update
  - Allow resizing the text input area in the post edit dialog
  - Prevent the repost condition "Only" from being combined with the image, video, or quote conditions in the realtime feed editor
  - Update displayed posts in realtime feeds when they are edited
  - Rework how realtime feeds are received so that they are less likely to slow down the user interface
- Fix
  - Fix an issue where other dialogs and menus appeared behind post dialogs after changing the stacking order of the post dialogs
  - Fix an issue where the options of the update method were cut off in the column settings dialog
  - Fix an issue where reposts were displayed in realtime feeds even when the conditions were set to no images, no videos, or excluding quotes
  - Fix an issue that could, in rare cases, cause a crash while receiving realtime feeds
  - Fix an issue where some of the memory used by a realtime feed column was not released after closing the column
  - Fix an issue where the list name was not displayed when a list condition was selected immediately after opening the realtime feed editor
  - Fix an issue where lists beyond the first 50 could not be selected in the realtime feed editor
  - Fix an issue where no error was displayed when fetching lists failed in the realtime feed editor
  - Fix an issue in realtime feeds where deletions of edited posts, and likes and reposts made before the edit, were not reflected

### v0.69.0 - 2026/12/18

- Add
  - Add the ability to change the position of a column by dragging and dropping its header
  - Add a feature to display articles compatible with Standard.site that the user subscribes to in a column
  - Add a tab to the profile that displays the Standard.site articles owned by that user
  - Add a feature to display a simplified version of Standard.site-compatible articles within Hagoromo
  - Add a pencil icon to posts that have been edited
  - Add a feature to view the edit history of a post (accounts logged in with OAuth need to log in again)
  - Add a feature to edit a post once within 5 minutes of posting (text, languages, and image ALT text)
- Update
  - Add a tooltip to the icon button
  - Strengthen connection security (login credentials are no longer passed on when a server redirects a request to a different server)
- Fix
  - Fix an issue where the real-time feed could fail to connect after switching its server
  - Fix an issue where posting could sometimes result in an error

### v0.68.0 - 2026/11/23

- Add
  - Add view count to the post details viewer
  - Add an image editor for attached images (crop, rotate, mosaic, shapes, arrows, freehand drawing, and pasting images)
- Update
  - Changed the real-time feed to show only the most recent reposts of the same post
  - Always remove metadata such as location information from attached images
- Fix
  - Change to display errors that occur during OAuth authentication in the login dialog

### v0.67.0 - 2026/11/10

- Add
  - Supports long posts of 300 characters or more via [mochott](https://mochott.site/) (requires agreement to mochott's Terms of Service, etc.)
- Update
  - Changes to Allow Resizing of Text Input Areas in Post-Dialog Boxes

### v0.66.0 - 2026/11/6

- Add
  - Add support for displaying long posts of 300 characters or more from [mochott](https://mochott.site/)
- Fix
  - Fix a bug where characters after a tag would sometimes disappear

### v0.65.0 - 2026/11/3

- Add
  - Support for profile links
- Update
  - Switch the Search API to V2
  - Improved behavior when an access token expires
- Fix
  - Fix for a bug related to specifying search dates
  - Fix an issue where other users' WhiteWind entries limited to the author were shown on their profiles
  - Fix an issue where blogs, likes, and reposts were not shown on the profiles of did:web accounts
  - Fix an issue where more items could not be loaded in the likes and reposts lists of other users
  - Fix an issue where labeler settings were not applied to posts shared in DMs
  - Fix the time displayed in the real-time feed status to show local time instead of UTC

### v0.64.0 - 2026/10/10

- Add
  - Support for displaying indexes in post threads (Excluding real-time feeds)
  - Add OAuth as an authentication method (the existing app password can still be used)
  - Add a setting for the lookback time of real-time feeds
  - Real-time feed columns added later also show posts already received within the lookback time
- Update
  - Move the error message display to the bottom-right of the window (clicking it reverts to the original display)
  - Change to the Real-Time Feed Initialization Process
  - Upgrade JetStream to V2
  - Real-time feeds now start receiving from 10 minutes earlier when first connected
  - Change the encryption method used when saving settings (Once opened in this version, files can no longer be decrypted in previous versions)
  - Speeding Up Log Update Processing

### v0.63.0 - 2026/6/18

- Add
  - Support for posts with 5 or more attached images
- Fix
  - Fix an issue where posts were not displayed when the quoted post contained 5 or more attached images

### v0.62.0 - 2026/6/12

- Update
  - Supports posts with 5 or more attached images
  - Update the suggested number of images when editing the real-time feed
- Fix
  - Fix an issue where Japanese translations were not applied to certain text

### v0.61.0 - 2026/6/5

- Add
  - Support for notifications when verified
- Update
  - Change the image size limit for posts to 2 MB
  - Change Qt version to 6.11.0 and related changes

### v0.60.0 - 2026/3/29

- Update
  - Change the settings so that the URL entered by the user is used as-is in the link card
  - Improvement of the progress display in the bottom right
  - Change the ability to minimize the statistics and logs dialog while it is being updated
- Fix
  - Fix an issue where the handle was not pre-filled in the post dialog when selecting “Send Mention” from the profile screen menu

### v0.59.0 - 2026/3/17

- Add
  - Suppot draft

### v0.58.0 - 2026/2/3

- Add
  - Support cash tag
- Update
  - Modified to allow other operations while the post dialog is displayed
  - Modified to allow moving the post dialog
  - Modified to allow opening multiple post dialogs simultaneously
- Fix
  - Fix the behavior of the vote button

### v0.57.0 - 2026/1/8

- Add
  - Supports TOKIMEKI Poll

## 2025

### v0.56.1 - 2025/12/30

- Fix
  - Fix an issue where the application might crash when displaying post threads

### v0.56.0 - 2025/11/26

- Add
  - Support for profile “pronouns” (display and update)
- Update
  - Modified to reflect changes immediately upon profile update
  - Modified to check website content during profile editing (whether it starts with “https://”)
  - Updated report reasons to follow official specifications

### v0.55.0 - 2025/10/19

- Update
  - Support for the Website field in profiles (display and updates)
  - Change the Alt text for image previews to display only one line, with the full text shown upon clicking
- Fix
  - Fix an issue where excessive alt text during image previews caused slow performance in Hagoromo

### v0.54.0 - 2025/9/11

- Add
  - Support for saved post

### v0.53.0 - 2025/9/3

- Add
  - Support for post subscription feature
- Update
  - Change text wrapping settings
- Fix
  - Modify the contents of the distribution package for Ubuntu

### v0.52.0 - 2025/7/12

- Add
  - Add related features to notify likes and reposts on reposts
  - Add settings for various notification functions

### v0.51.0 - 2025/6/15

- Update
  - Change the column settings for "Following" to show replies to yourself when "Reply to unfollowed users" is turned off
  - Change to background processing of posts
  - Change to show who reposted in the repost tab of the profile
- Fix
  - Fix the repost and like tabs on the profile screen so that they now function properly
  - Fix a bug where lists could not be registered without icons

### v0.50.0 - 2025/5/18

- Add
  - Add a feature to retrieve blured text posted on Skyblur
  - Add live streaming information display function
- Update
  - Changing the handling of whitespace in posts
- Fix
  - Fix behavior of manually closing detailed information when viewing a column account profile
  - Fix behavior when multiple posts to be translated exist in the same column
  - Fix the layout of account information in posts

### v0.49.0 - 2025/4/29

- Add
  - Support DM reactions
  - Support display of the verification badge

### v0.48.0 - 2025/3/26

- Add
  - Add a chat notification to the bottom right of the window
  - Add a display to the account dialog to indicate whether or not chat can be used
  - Add a function that allows you to manually collapse profile details
- Update
  - Change the layout of the settings dialog
  - Support for atproto-proxy when accessing PDS
  - Change accounts that cannot use chat to be unselectable in the column addition dialog

### v0.47.0 - 2025/2/24

- Add
  - Add a function that allows you to select the destination of the real-time feed
  - Add "Followers you know" to the profile page
- Update
  - Change so that the real-time feed will automatically reconnect when it disconnects
  - Relaxing the conditions for redirects when obtaining OGP
  - Change intaraction settings so that they can be synchronized with the official app
- Fix
  - Fix for cases where the current setting for post-post responses cannot be displayed correctly

### v0.46.0 - 2025/2/8

- Add
  - Add a video tab to user's profile
- Update
  - Change the API access destination to the same as the official one
  - Change to display the label icons assigned by the labeler
  - Change so that you can choose followers with reply restrictions
- Fix
  - Fix a bug where the list would not load when setting reply restrictions from the post dialog

### v0.45.0 - 2025/1/23

- Add
  - Add a function to display the status of the real-time feed
- Update
  - Improve the processing load of real-time feeds

### v0.44.0 - 2025/1/11

- Fix
  - Fix a case where hiding content using content filter settings did not work
  - Fix a bug that prevented the correct management of targets when the second or subsequent account was set as the main account

### v0.43.0 - 2025/1/5

- Add
  - Add a shortcut to open `Add column` dialog
- Update
  - Change the video icon
  - Change the label display content
  - Change the calculation process for adjusting the display size

## 2024

### v0.42.0 - 2024/12/22

- Add
  - When the post date and time is more than 24 hours out of sync, an archive display is added
- Update
  - Change Qt version to 6.8.1 and related changes
  - Change to include reposts in the log
  - Improve the log UI
  - Change to reflect when there is a like or repost on a post that has already been received in real-time feed
  - Changes to reflect posts deleted in real-time feed
- Fix
  - Fixed a bug where the feedback from liking or reposting in real-time feed was out of sync

### v0.41.0 - 2024/12/3

- Add
  - Add function for creating realtime feeds
- Fix
  - Fix a case where the link card failed to send
  - Fix the display of video thumbnails in the quote post
  - Fix a bug that prevented posts with videos that had been given moderation labels from being hidden

### v0.40.0 - 2024/11/1

- Add
  - Add a link to user's profile if user is registered with Linkat
  - Support for accepting attached images by drag and drop
- Update
  - Change the format of the embedded via in the post
  - Change the internal format of feed storage to V2
  - Keeping up with jetstream changes

### v0.39.0 - 2024/10/12

- Add
  - Add labels set for the account to the post thread
  - Add a function to copy hashtags
- Update
  - Change the display format of the profile label
  - Reduces the amount of data transmitted in real-time feeds
- Fix
  - Fix the layout when there is no thumbnail image on the link card
  - Fix a case where the information on the link card could not be obtained

### v0.38.0 - 2024/9/28

- Update
  - Make the implementation of pinned posts officially compliant
  - Change the flow when there are unauthenticated accounts
- Fix
  - Fix the display of posts quoted from labeled posts

### v0.37.0 - 2024/9/22

- Add
  - Supports thumbnail display of videos (click to go to the official site)
  - Support for setting whether or not to allow quotations (when posting, after posting)
  - Handling of basic settings for whether or not to allow quotations
- Update
  - Improved the layout of the buttons that operate the post
- Fix
  - Fix a bug that prevented the translation function from working in post threads
  - Fix a bug that only allowed thread muting to be done in posts in the middle of a thread
  - Fix a bug that only posts with reply restrictions already set could have their settings changed later

### v0.36.0 - 2024/9/1

- Add
  - Supports displaying a list of quotations
  - Displays the number of quotations in a post
- Fix
  - Fix the auto-update item that was hidden in the column settings.

### v0.35.0 - 2024/8/3

- Add
  - Support for real-time feeds (technical preview)
- Update
  - Change so that the translation results are shared throughout the app
  - Change OGP character code judgment process

### v0.34.0 - 2024/7/16

- Add
  - Support for thread mute
- Update
  - Change so that the member's information is displayed at the top of the chat message screen
  - Change the context menu to a compact design

### v0.33.0 - 2024/7/1

- Update
  - Support for quoting posts in chat
  - Add conditions such as dates to the post search
  - Support for Starter Pack notifications
- Fix
  - Fix the initial settings when adding a timeline column
  - Fixed so that the URL is displayed when the mouse cursor is moved over the WhiteWind article

### v0.32.0 - 2024/6/5

- Add
  - Display WhiteWind entries in user profile
- Fix
  - Fix a bug that caused an error when reacting to unexpected records
  - Fix a bug that caused reposts and likes from other PDS users to fail

### v0.31.0 - 2024/5/31

- Add
  - Add the feature to switch the display language
  - Add the date of registration to account profile
  - Add the feature to view handle history from profile
  - Add chat feature
- Update
  - Change so that the moderation service to which reports are sent can be selected using the report function

### v0.30.0 - 2024/5/11

- Add
  - Add log reference function
- Update
  - Adjust link card layout
- Fix
  - Fix a bug that caused a post to be mistakenly displayed as a pinned post when the post was pinned in someone else's profile
  - Corrected layout of content filter dialog
  - Improved processing of reading link card information(OGP)

### v0.29.0 - 2024/5/2

- Add
  - Supports login with MFA (deprecated)
  - Display PDS belonging to user's profile
  - Display pinned a post in user's profile
- Fix
  - Fix display layout of handles, etc

### v0.28.0 - 2024/4/20

- Add
  - Support for aggregate display of notifications
  - Add per-column setting for whether notifications are displayed in the aggregate
  - Support for sequential posts with 4 or more images attached
  - Add progress indicator to post dialog
- Update
  - Adjusted post dialog layout

### v0.27.0 - 2024/4/6

- Add
  - Mute and Block Lists
  - Listing of muted and blocked lists
- Update
  - Content filter settings to support the new label system
  - Support switching from post URL to quote in post dialog
  - Change to allow reposting, etc. even while columns are loading

### v0.26.0 - 2024/3/21

- Add
  - Support muted word
  - Add list of blocked and muted accounts
- Update
  - Remove self-labels that should not be set from the selection candidates when posting
  - Internal updates to maintain compatibility with the new label system
  - Added aspect ratio to attached images
- Fix
  - Fixed a situation where the tab button in the profile was sticking out.

### v0.25.0 - 2024/3/2

- Add
  - Function to hide reposts (the following can be set individually)
    - Reposts of your posts
    - Reposts by you
  - Move columns with the cursor keys
- Update
  - Change to allow selection of search method when clicking on a hashtag
  - Change to add # when searching for hashtags
- Fix
  - Fix a bug that caused display corruption with unexpected facets

### v0.24.0 - 2024/2/23

- Add
  - Support for "from:me" in post search
  - Function to change reply limits later
  - Function to hide reposts (the following can be set individually)
    - Reposts by the user
    - Reposts of users followed
    - Reposts of users you do not follow
- Fix
  - Fixed a bug in reply restrictions that prevented the selection of combinations of mentions, etc.

### v0.23.0 - 2024/2/17

- Add
  - Function to adjust scroll velocity
  - Support for the list card (post and display)
- Update
  - Change the image layout to be able to choose from four different layouts
- Fix
  - Failure to play animated GIFs of a PDS different from the account
  - Failure to create a card when a handle was used in the feed URL

### v0.22.1 - 2024/2/14

- Update
  - Target item also displays busy indicator when adding/deleting listings
- Fix
  - Fixed a bug that caused the reply limit setting to be empty when adding a new account

### v0.22.0 - 2024/2/12

- Add
  - Display of registered lists in the profile view
  - Function to cache list entries
    - Display of loading and progress at the bottom right of the window at startup
  - Faster loading of the Add/Remove Lists dialog
  - Reload button in add/delete list dialog
  - Display account loading on startup at the bottom right corner of the window
  - Function to copy the official URL into the profile menu
- Update
  - Move the account icon in the post dialog into the combo box

### v0.21.0 - 2024/2/1

- Add
  - Post display and posting support for posts containing quotes and link cards
- Update
  - Changed to be able to close the display of Mention Candidates with Esc
- Fix
  - Support for posts that cannot be displayed in notifications
  - Fixed layout of settings dialog

### v0.20.0 - 2024/1/15

- Add
  - Add indication of character limit (list name, Alt text)
  - Adjust link card title and description with character limit
  - Display of candidate users to be mentions
  - Display of Likes on feeds in notifications
  - Support for multi-line layouts
- Update
  - Support for read notifications (can be turned on/off in settings)
  - Limit replies to 5 selectable replies.

## 2023

### v0.19.0 - 2023/12/31

- Add
  - Setting to hide the version information in the main window
  - Function to switch how posts are displayed when updating feed (one at a time or all at once)
  - Function to copy the official URL of a post
  - Function to save space in the profile
- Fix
  - Character encoding judgment when retrieving OGP

### v0.18.0 - 2023/12/24

- Add
  - Support for Reply Limitations
- Update
  - Update not to display `!no-unauthenticated` label in profile
- Fix
  - Fix to be able to create link cards with Youtube sharing URLs
  - Fixed to be able to create lists without icon images

### v0.17.0 - 2023/12/4

- Add
  - Function to update your profile
  - Function to update information in the listings

### v0.16.0 - 2023/11/25

- Add
  - Support for animated GIFs
- Update
  - Change search API to official one
- Fix
  - Bug in content filter settings Show was not reflected correctly
  - Bug in the registration process to the list

### v0.15.0 - 2023/11/11

- Add
  - Add font selection function
- Update
  - Change default font
  - Change to be able to add itself to the list
- Fix
  - Fix column cursor position
  - Fix the content of the message when an error occurs
  - Fix clipping process of icons to be registered in the list
  - Fix scrolling when post dialog is about to overflow

### v0.14.1 - 2023/11/2

- Fix
  - Fix clip process for avatar image in list

### v0.14.0 - 2023/11/1

- Add
  - Support for curation lists
  - Ability to display only the reps to users you follow.
- Update
  - Change display position when adding columns
- Fix
  - Fix to handle correctly when a slash is specified at the end of the URL of a service
  - Fix error log

### v0.13.0 - 2023/10/8

- Add
  - Display and post hashtags (in text)
  - Display post tags (post thread only)
- Update
  - Update to also show behind the base post in post threads
  - Display lines between posts in post threads
- Fix
  - Fixed a bug that may cause image sending to fail
  - Fixed error in profile feed list

### v0.12.0 - 2023/9/18

- Add
  - Add feed list to profile
  - Add labels set for accounts in follow list, etc.
  - Add support for "Open in Official", "Save", and "Drop" custom feeds in columns
  - Add ability to notify of communication related errors
- Update
  - Update authentication process at startup
  - Change list refresh to manual in add column dialog
- Fix
  - Fix handling of HTML escaping characters in post body
  - Fix failure to add root information when replying in notification and post threads
  - Fix OGP processing

### v0.11.0 - 2023/9/9

- Add
  - Continue loading support
  - ALT text support (display, post)
  - Post Likes and Reposted Account Listing support
  - Supports feed card post
- Update
  - Improved link card parsing process

### v0.10.0 - 2023/8/27

- Add
  - Add app icons (except for Linux version)
  - Add information on post thread based on post (label, language, date/time, via)
  - Add indication of whether a user is on mute in user information such as follow list
  - Add the ability to set the main target from multiple accounts
- Update
  - Change to display all posts at once when the column is empty
  - Change tab button in profile to an icon
  - Change moderation-related menu items in own profile to not selectable
  - Change font size adjustment to scale function for entire layout
- Fix
  - Fix disabled language and label buttons during post processing
  - Fix layout of columns when viewing post threads, etc.
  - Fix mode when searching again after user search
  - Fix unavailability of search button for custom feeds

### v0.9.0 - 2023/8/16

- Add
  - Function to add self-labeling to post
  - Display images within the quote
  - Warns when the post being quoted is muted or labeled
  - Support for labels that hide the entire content of the post and warn
- Fix
  - Fix to remove Exif when attaching image files less than 1Mbyte

### v0.8.0 - 2023/8/12

- Add
  - Support for content filters
    - Display posts according to labels
    - Display labels on profiles
    - Add per-label display settings
  - Added media tab to profile
- Fix
  - Changed so that posts cannot be posted when the post content exceeds 300 characters

### v0.7.0 - 2023/7/23

- Add
  - Shortcut to display the corresponding column by pressing a number key
  - Shortcut to display the leftmost and rightmost columns by pressing Ctrl+Left, Ctrl+Right
  - Posting quotations with images
  - Display quotations with images
- Fix
  - Fixes cases where post dialog layout is broken

### v0.6.0 - 2023/7/18

- Add
  - Display user's feed in a new column from profile
  - Display profile by clicking on icon in column header
  - Display URLs in profiles as hyperlinks
  - Collapsed display of muted user's posts
  - Display feed cards in post
  - Function to post link cards
  - Language settings when posting
  - Delete a post
  - Mute, block and report a user
  - Report a post
  - Display mute and block status on profile
  - Adjust scroll position when added column is off screen
- Fix
  - Fixed a bug where URLs could not include anchor links in the determination of URLs.

### v0.5.0 - 2023/7/2

- Add
  - Function to select to show/hide by type in notification column settings
  - Add "via" to post
- Fix
  - Fixed sort order for custom feeds in list of types in add column dialog
  - Fixed bug where token refresh was not propagated to columns properly

### v0.4.1 - 2023/6/25

- Fix
  - Fixed that the reply button did not work.

### v0.4.0 - 2023/6/25

- Add
  - Function to open in official
  - Function to copy post to clipboard
  - Function to adjust font size (post body only)
- Change
  - Optimization of column swapping process
- Fixe
  - Fixed a bug that the selection target is not displayed in the add column dialog immediately after adding an account
  - Forgot to add GUI translation data (Japanese)

### v0.3.0 - 2023/6/18

- Add
  - Custom feed support
  - Japanese translation data
- Fix
  - Display URL on link card hover in post thread

### v0.2.0 - 2023/6/11

- Add
  - Search function (post and user)
  - Mention function in post (implemented in `@handle`)
  - Mentioned handle in post to be a link
  - Display mentions in notifications
  - Display the URL that actually opens when you hover over the URL in the lower left corner of the window
- Change
  - Open Google Translate when the API key of DeepL is not set in the translation settings
  - Show more threads in post threads when clicking on a post other than the one that is the basis of the post.
- Fix
  - Retrieve icon and other information when adding an account

### v0.1.0 - 2023/6/2

- This is a trial release.
