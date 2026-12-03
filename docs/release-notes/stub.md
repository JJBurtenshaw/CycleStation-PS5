## 1.0.0

Faster with big libraries and games on NFS shares (from the work on MegaStation):
- A folder of games on an NFS share lists in a few seconds instead of half a minute: the files' sizes come with the folder's listing, and no game is opened while the shelf is built
- Covers catch up at once after a fast scroll: the ones the shelf stops at come first, three are decoded at a time, and the covers near the cursor stay loaded
- The shelf scrolls smoothly with a thousand games on it
