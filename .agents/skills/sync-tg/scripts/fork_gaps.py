"""List the lines a Telegram update adds that this fork's behavior depends on.

Usage: python3 fork_gaps.py <merge-base> <upstream commit>
"""
import re
import subprocess
import sys

RULES = [
	(r'\b(isPremium|premium)\(\)|PremiumValue\(',
		'Local Premium answers yes here. What the server gives only to real '
		'Premium needs UserDataFlag::Premium; the AyuGram translation '
		'providers need no Premium at all.'),
	(r'[.>]scheduled\b|\bSend(Options|Action) (&|&&)?\w+( = [^,;]*)?[,)]',
		'Ghost Mode turns a send into a scheduled one with '
		'applyGhostScheduling(), a few seconds ahead. Call it after the last '
		'wait (undo, transcription, paid batch), skip a wait that would use '
		'the time up, and treat the result as a normal send, not as one the '
		'user scheduled.'),
	(r'silentByDefault|sendSilent\(|[.>]silent\b',
		'Ghost Mode can send without sound by default, which turns the '
		'"silent" choice and its label around. ShouldSendSilent() on a '
		'choice that it already made turns it back: set silentResolved.'),
	(r'MTP\w+_(Read|Report|Received|Set\w*Typing|UpdateStatus)\w*\(',
		'Ghost Mode stops read receipts, typing and reports, also those of '
		'a new kind of chat.'),
	(r'\bOpenUrl\(',
		'A link from a message goes through getLinkToOpen() and '
		'AyuUrlHandlers::IsUnsafeExternalUrl() before it is opened.'),
	(r'getTextWithAppliedMarkdown\(|[.>]clearSelectionRequest\(',
		'A new chat section needs what the others have from this fork: '
		'TextSpacing::ForSending() on the text, and the message shot and '
		'select between buttons of the top bar.'),
	(r'forwardMessages\(|HistoryItemsList|allowsForward\(',
		'Some messages can be forwarded only through AyuForward. A new way '
		'to forward has to use it or not be offered for them.'),
	(r'recentRepliers|recentReactions|recentViewers',
		'Blocked people are hidden. Lists and counts of people leave them '
		'out, see FiltersController::isBlocked().'),
]


def git(*args):
	return subprocess.run(
		('git', '-c', 'core.quotePath=false', *args),
		check=True, capture_output=True, encoding='utf-8', errors='replace',
	).stdout


def added_lines(base, upstream):
	source = 'Telegram/SourceFiles/'
	diff = git(
		'diff', '--unified=0', '--no-color', '--no-ext-diff', '--no-renames',
		'--src-prefix=a/', '--dst-prefix=b/', base, upstream, '--', source,
		f':!{source}test', f':!{source}tests')
	path, new, number, left = '', False, 0, 0
	for line in diff.split('\n'):
		if left and line.startswith('+'):
			yield path, new, number, line[1:].strip()
			number += 1
			left -= 1
		elif line.startswith('--- '):
			new = (line == '--- /dev/null')
		elif line.startswith('+++ '):
			path = line[4:].removeprefix('b/' + source)
		elif hunk := re.match(r'@@ -\S+ \+(\d+)(?:,(\d+))? @@', line):
			number = int(hunk[1])
			left = int(hunk[2] or 1)


def main():
	if len(sys.argv) != 3:
		sys.exit(__doc__)
	lines = list(added_lines(*sys.argv[1:]))
	if not lines:
		sys.exit('No added source lines between these commits.')
	for pattern, advice in RULES:
		print(f'\n## {advice}')
		for path, new, number, text in lines:
			if re.search(pattern, text):
				mark = ' (new file)' if new else ''
				print(f'{path}:{number}{mark}: {text}')


if __name__ == '__main__':
	main()
