/*
 * ChordTableEditor.cpp - window for editing the chord table
 *
 * Copyright (c) 2016-2026 Riki Sluga <rikislav/at/gmail.com>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#include "ChordTableEditor.h"

#include <algorithm>
#include <atomic>

#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QTimer>

#include "AudioEngine.h"
#include "AutomatableSlider.h"
#include "ChordTable.h"
#include "ComboBox.h"
#include "ConfigManager.h"
#include "ControllerConnection.h"
#include "DataFile.h"
#include "embed.h"
#include "Engine.h"
#include "FileDialog.h"
#include "FontHelper.h"
#include "GuiApplication.h"
#include "Knob.h"
#include "LcdSpinBox.h"
#include "LedCheckBox.h"
#include "InstrumentTrack.h"
#include "InstrumentTrackView.h"
#include "InstrumentTrackWindow.h"
#include "MainWindow.h"
#include "MidiClient.h"
#include "MidiEvent.h"
#include "MidiEventProcessor.h"
#include "MidiPort.h"
#include "Note.h"
#include "Song.h"
#include "SubWindow.h"

namespace lmms::gui
{


//! Receives the keys played on all MIDI inputs and passes them to the editor
class ChordTableEditor::MidiListener : public MidiEventProcessor
{
public:
	explicit MidiListener(ChordTableEditor* editor) :
		m_editor(editor),
		m_port(ChordTableEditor::tr("Chord table"), Engine::audioEngine()->midiClient(), this, nullptr,
			MidiPort::Mode::Input)
	{
	}

	void setListening(bool on)
	{
		// Read again each time, to include inputs connected since the last time
		const auto ports = m_port.readablePorts();
		for (auto it = ports.begin(); it != ports.end(); ++it) { m_port.subscribeReadablePort(it.key(), on); }
		m_listening = on;
	}

	//! Raw MIDI clients have no list of inputs and always pass their events on
	bool hasInput() const
	{
		return Engine::audioEngine()->midiClient()->isRaw() || !m_port.readablePorts().isEmpty();
	}

	void processInEvent(const MidiEvent& event, const TimePos&, f_cnt_t) override
	{
		if (!m_listening) { return; }

		bool pressed = false;
		switch (event.type())
		{
			case MidiNoteOn: pressed = event.velocity() > 0; break;
			case MidiNoteOff: break;
			default: return;
		}

		// MIDI events may come from another thread
		const int key = event.key();
		QMetaObject::invokeMethod(m_editor, [editor = m_editor, key, pressed] { editor->learnKey(key, pressed); },
			Qt::QueuedConnection);
	}

	void processOutEvent(const MidiEvent&, const TimePos&, f_cnt_t) override {}

private:
	ChordTableEditor* m_editor;
	std::atomic<bool> m_listening = false;
	MidiPort m_port;
};



ChordTableEditor::ChordTableEditor() :
	m_chordModel(nullptr, tr("Selected chord"))
{
	setWindowIcon(embed::getIconPixmap("chord"));
	setWindowTitle(tr("Chord table"));

	const auto table = Engine::chordTable();

	auto layout = new QVBoxLayout(this);
	auto topLayout = new QGridLayout();
	topLayout->setSpacing(3);
	topLayout->setColumnStretch(0, 1);
	layout->addLayout(topLayout);

	auto chordCombo = new ComboBox();
	chordCombo->setModel(&m_chordModel);
	chordCombo->setToolTip(tr("The chord being edited. Click to choose another one. Instruments choose their "
		"chords from this same list."));
	topLayout->addWidget(chordCombo, 0, 0);

	m_nameEdit = new QLineEdit();
	m_nameEdit->setToolTip(tr("Type a name and press Enter to keep the chord as it is now as a new chord, at the end "
		"of the list. The chosen chord goes back to how it was when you chose it. To rename the chosen chord "
		"instead, click \"Rename\". Right after \"New chord\" or \"Clone chord\", Enter just names the new chord."));
	auto renameButton = new QPushButton(tr("Rename"));
	renameButton->setToolTip(tr("Gives the chosen chord the name typed on the left, keeping all its changes. "
		"Instruments show the new name at once."));
	auto nameLayout = new QHBoxLayout();
	nameLayout->setSpacing(3);
	nameLayout->addWidget(m_nameEdit, 1);
	nameLayout->addWidget(renameButton);
	topLayout->addLayout(nameLayout, 1, 0);

	const auto addButton = [&](const QString& text, const QString& toolTip, int row, int column)
	{
		auto button = new QPushButton(text);
		button->setToolTip(toolTip);
		topLayout->addWidget(button, row, column);
		return button;
	};
	auto newButton = addButton(tr("New chord"), tr("Adds a chord with one note at the end of the list. "
		"Give it a name, then add notes with \"Add note\" or play it with \"Learn from MIDI\"."), 0, 1);
	auto cloneButton = addButton(tr("Clone chord"), tr("Adds a copy of this chord at the end of the list, "
		"to make a variant without changing the original."), 1, 1);
	m_removeChordButton = addButton(tr("Delete chord"), tr("Removes this chord from the list. Instruments that "
		"use it switch to the first chord. The last chord can not be deleted."), 0, 2);
	auto resetButton = addButton(tr("Reset table"), tr("Throws away all changes made to the chords of this "
		"project and goes back to the built-in chords."), 1, 2);
	auto openButton = addButton(tr("Open"), tr("Replaces all chords with a table saved earlier (.ctd file)."), 0, 3);
	auto saveButton = addButton(tr("Save"), tr("Saves all chords to a .ctd file, to use them in other projects. "
		"The project keeps its own copy anyway."), 1, 3);
	auto addNoteButton = addButton(tr("Add note"), tr("Adds a note at the end of this chord. "
		"Then set its distance from the played note with KEY."), 0, 4);
	m_learnButton = addButton(tr("Learn from MIDI"), tr("Click, then play the chord on your MIDI keyboard, "
		"all keys together or one after the other. When you let go of all keys, they replace the notes of this "
		"chord. Each key becomes its distance from the lowest C played or lying between the keys "
		"(C-E-G gives 0, 4, 7, G-B-D gives -5, -1, 2), or else from the C below them (E-G-B gives 4, 7, 11). "
		"Their other settings start "
		"from the defaults. Click again to stop without changes."), 1, 4);
	m_learnButton->setCheckable(true);
	m_undoLearnButton = addButton(tr("Undo learn"), tr("Puts back the chord as it was before the last "
		"\"Learn from MIDI\". Possible until the chords are changed in another way."), 2, 4);
	m_undoLearnButton->setEnabled(false);
	m_playChordButton = addButton(tr("Play chord"), QString(), 2, 2);
	m_playChordButton->setCheckable(true);
	m_playArpeggioButton = addButton(tr("Play arpeggio"), QString(), 2, 3);
	m_playArpeggioButton->setCheckable(true);
	m_previewRefreshTimer = new QTimer(this);
	m_previewRefreshTimer->setSingleShot(true);
	m_previewRefreshTimer->setInterval(80);
	connect(m_previewRefreshTimer, &QTimer::timeout, this, &ChordTableEditor::refreshPreview);
	m_previewLabel = new QLabel();
	m_previewLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	topLayout->addWidget(m_previewLabel, 2, 0, 1, 2);
	m_learnStatus = new QLabel();
	m_learnStatus->setWordWrap(true);
	m_learnStatus->setToolTip(tr("Messages of the editor: what was learned, added, renamed or put back"));
	topLayout->addWidget(m_learnStatus, 3, 0, 1, 5);

	auto scrollArea = new QScrollArea();
	m_scrollArea = scrollArea;
	scrollArea->setFrameStyle(QFrame::NoFrame);
	scrollArea->setWidgetResizable(true);
	m_notesWidget = new QWidget();
	m_notesLayout = new QHBoxLayout(m_notesWidget);
	m_notesLayout->setContentsMargins(0, 0, 0, 0);
	m_notesLayout->setSpacing(3);
	m_notesLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	scrollArea->setWidget(m_notesWidget);
	layout->addWidget(scrollArea, 1);

	connect(newButton, &QPushButton::clicked, this, &ChordTableEditor::addChord);
	connect(cloneButton, &QPushButton::clicked, this, &ChordTableEditor::cloneChord);
	connect(m_removeChordButton, &QPushButton::clicked, this, &ChordTableEditor::removeChord);
	connect(resetButton, &QPushButton::clicked, this, &ChordTableEditor::resetTable);
	connect(openButton, &QPushButton::clicked, this, &ChordTableEditor::openFile);
	connect(saveButton, &QPushButton::clicked, this, &ChordTableEditor::saveFile);
	connect(m_learnButton, &QPushButton::toggled, this, &ChordTableEditor::setLearning);
	// Only when the user stops it, not when the chord is entered
	connect(m_learnButton, &QPushButton::clicked, this, [this](bool checked)
	{
		if (!checked) { m_learnStatus->setText(tr("Stopped. The chord was not changed.")); }
	});
	connect(m_undoLearnButton, &QPushButton::clicked, this, &ChordTableEditor::undoLearn);
	connect(m_playChordButton, &QPushButton::toggled, this, [this](bool on) { play(on, false); });
	connect(m_playArpeggioButton, &QPushButton::toggled, this, [this](bool on) { play(on, true); });
	connect(addNoteButton, &QPushButton::clicked, this, [this, table]
	{
		m_editingSelected = true;
		table->addNote(m_chordModel.value());
		m_editingSelected = false;
		Engine::getSong()->setModified();
	});
	connect(m_nameEdit, &QLineEdit::returnPressed, this, &ChordTableEditor::addChordWithName);
	connect(renameButton, &QPushButton::clicked, this, &ChordTableEditor::renameSelectedChord);

	table->updateComboModel(m_chordModel);
	connect(&m_chordModel, &ComboBoxModel::dataChanged, this, &ChordTableEditor::updateForm);
	connect(table, &ChordTable::aboutToChange, this, &ChordTableEditor::clearNotes);
	connect(table, &ChordTable::changed, this, &ChordTableEditor::updateChords);
	connect(table, &ChordTable::chordRenamed, this, &ChordTableEditor::updateChordName);
	updateForm();

	SubWindow* subWin = getGUI()->mainWindow()->addWindowedWidget(this);
	subWin->setAttribute(Qt::WA_DeleteOnClose, false);
	setMinimumSize(480, 480);
	subWin->hide();
}




ChordTableEditor::~ChordTableEditor() = default;




void ChordTableEditor::showEvent(QShowEvent* event)
{
	updatePreviewLabel();
	QWidget::showEvent(event);
	// After the layout has been done
	QTimer::singleShot(0, this, &ChordTableEditor::fitNotesHeight);
}




void ChordTableEditor::fitNotesHeight()
{
	const auto subWindow = parentWidget();
	if (subWindow == nullptr || !isVisible() || m_notesLayout->count() == 0) { return; }

	const int missing = m_notesWidget->sizeHint().height() - m_scrollArea->viewport()->height();
	if (missing <= 0) { return; }

	int height = subWindow->height() + missing;
	int y = subWindow->y();
	if (const auto workspace = subWindow->parentWidget())
	{
		height = std::min(height, workspace->height());
		y = std::max(0, std::min(y, workspace->height() - height));
	}
	subWindow->setGeometry(subWindow->x(), y, subWindow->width(), height);
}




void ChordTableEditor::hideEvent(QHideEvent* event)
{
	// Not when the main window is minimized
	if (!event->spontaneous())
	{
		m_learnButton->setChecked(false);
		m_playChordButton->setChecked(false);
		m_playArpeggioButton->setChecked(false);
	}
	QWidget::hideEvent(event);
}




void ChordTableEditor::showChord(int index, InstrumentTrack* track)
{
	if (track != nullptr) { m_previewTrack = track; }
	m_chordModel.setValue(index);
	updatePreviewLabel();
	parentWidget()->show();
	show();
	setFocus();
	parentWidget()->raise();
}




void ChordTableEditor::clearNotes()
{
	while (auto item = m_notesLayout->takeAt(0))
	{
		delete item->widget();
		delete item;
	}
}




void ChordTableEditor::updateForm()
{
	clearNotes();

	const auto table = Engine::chordTable();
	const auto chord = table->chord(m_chordModel.value());
	if (chord == nullptr) { return; }

	if (m_chordModel.value() != m_originalChord) { rememberOriginal(); }
	if (m_chordModel.value() != m_freshChord) { m_freshChord = -1; }

	// Do not move the cursor while the user is typing
	if (m_nameEdit->text() != chord->getName()) { m_nameEdit->setText(chord->getName()); }
	m_removeChordButton->setEnabled(table->size() > 1);

	for (int i = 0; i < chord->size(); ++i)
	{
		m_notesLayout->addWidget(createNoteWidget(chord->note(i), i));
	}
	QTimer::singleShot(0, this, &ChordTableEditor::fitNotesHeight);
	// Another chord was chosen, or notes were added or removed
	if (m_playingTrack) { m_previewRefreshTimer->start(); }
}




void ChordTableEditor::updateChords(int removedChord)
{
	// After any other change, the saved chord could be put back in the wrong place
	if (!m_changingChord) { clearUndo(); }
	// The chords were replaced or moved: remember the selected one as it is now
	if (!m_changingChord && !m_editingSelected) { m_originalChord = -1; }

	{
		// The form is updated below, once
		const QSignalBlocker blocker(&m_chordModel);
		Engine::chordTable()->updateComboModel(m_chordModel, removedChord);
	}
	updateForm();
	update();
}




void ChordTableEditor::updateChordName(int index)
{
	const auto name = Engine::chordTable()->chord(index)->getName();
	m_chordModel.replaceItem(index, name);
	if (index == m_chordModel.value() && m_nameEdit->text() != name) { m_nameEdit->setText(name); }
}




QWidget* ChordTableEditor::createNoteWidget(ChordNote* note, int index)
{
	auto frame = new QFrame();
	frame->setFrameStyle(static_cast<int>(QFrame::Panel) | static_cast<int>(QFrame::Raised));
	auto layout = new QVBoxLayout(frame);
	layout->setSpacing(6);

	const auto addKnob = [&](const QString& label, const QString& hint, const QString& unit, FloatModel& model,
		const QString& toolTip)
	{
		auto knob = new Knob(KnobType::Bright26, label, frame);
		knob->setModel(&model);
		knob->setHintText(hint, unit);
		knob->setToolTip(toolTip);
		layout->addWidget(knob, 0, Qt::AlignHCenter);
	};
	addKnob(tr("VOL"), tr("Volume, relative to the played note:"), "%", note->m_volumeModel,
		tr("Volume of this note, in percent of the played note. Drag up or down; double-click to type a value."));
	addKnob(tr("PAN"), tr("Panning, added to that of the played note:"), "", note->m_panningModel,
		tr("Panning of this note: left below 0, right above 0, added to the played note's panning."));
	addKnob(tr("LEN"), tr("Length. Stacked notes can only be shorter, arpeggio notes also longer:"), "%",
		note->m_lengthModel, tr("Length of this note, in percent. In an arpeggio it can be shorter or longer; "
		"in a stacked chord only shorter."));

	auto keySpin = new LcdSpinBox(3, frame, tr("Key"));
	keySpin->setLabel(tr("KEY"));
	keySpin->setToolTip(tr("Distance from the played note in semitones: 4 is a major third, 7 a fifth, "
		"12 an octave, negative values go down. Drag up or down, or use the slider below."));
	keySpin->setModel(&note->m_keyModel);
	layout->addWidget(keySpin, 0, Qt::AlignHCenter);

	auto keySlider = new AutomatableSlider(frame, tr("Key"));
	keySlider->setOrientation(Qt::Vertical);
	keySlider->setModel(&note->m_keyModel);
	keySlider->setPageStep(1);
	keySlider->setFixedSize(26, 80);
	keySlider->setToolTip(keySpin->toolTip());
	layout->addWidget(keySlider, 0, Qt::AlignHCenter);

	const auto addLed = [&](const QString& label, const QString& toolTip, LedCheckBox::LedColor color, BoolModel& model)
	{
		auto led = new LedCheckBox(label, frame, label, color, false);
		led->setModel(&model);
		led->setToolTip(toolTip);
		layout->addWidget(led);
	};
	addLed(tr("Active"), tr("If off, the note is left out, as if it was not in the chord"),
		LedCheckBox::LedColor::Green, note->m_activeModel);
	addLed(tr("Silent"), tr("The note takes its place in the arpeggio, but is not heard"),
		LedCheckBox::LedColor::Red, note->m_silencedModel);
	addLed(tr("Random"), tr("Key and panning are random, between minus and plus their value"),
		LedCheckBox::LedColor::Yellow, note->m_randomModel);
	addLed(tr("Bare"), tr("Only the key is used. Volume, panning, length and \"Silent\" are ignored."),
		LedCheckBox::LedColor::Yellow, note->m_bareModel);

	// These buttons delete themselves by changing the table, so their clicks have to be queued
	auto cloneButton = new QPushButton(tr("Clone"));
	cloneButton->setToolTip(tr("Inserts a copy of this note right after it, with all its settings."));
	connect(cloneButton, &QPushButton::clicked, this, [this, index]
	{
		m_editingSelected = true;
		Engine::chordTable()->cloneNote(m_chordModel.value(), index);
		m_editingSelected = false;
		Engine::getSong()->setModified();
	}, Qt::QueuedConnection);
	layout->addWidget(cloneButton);

	auto removeButton = new QPushButton(tr("Delete"));
	removeButton->setEnabled(index > 0);
	removeButton->setToolTip(index > 0 ? tr("Removes this note from the chord.")
		: tr("The first note can not be removed, a chord needs at least one note."));
	connect(removeButton, &QPushButton::clicked, this, [this, index] { removeNote(index); }, Qt::QueuedConnection);
	layout->addWidget(removeButton);
	// Keep everything at the top when the window is taller than needed
	layout->addStretch(1);

	// Ask to save the project after changes made by the user, but not after those made by automation
	for (AutomatableModel* model : std::initializer_list<AutomatableModel*>{&note->m_keyModel, &note->m_volumeModel,
		&note->m_panningModel, &note->m_lengthModel, &note->m_activeModel, &note->m_silencedModel, &note->m_randomModel, &note->m_bareModel})
	{
		connect(model, &Model::dataChanged, frame, [this, model]
		{
			if (model->controllerConnection() == nullptr && !model->isAutomated()) { Engine::getSong()->setModified(); }
			if (m_playingTrack) { m_previewRefreshTimer->start(); }
		});
	}

	return frame;
}




bool ChordTableEditor::confirm(const QString& title, const QString& text)
{
	return QMessageBox::warning(this, title, text, QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok;
}




QString ChordTableEditor::presetDir() const
{
	const QString dir = ConfigManager::inst()->userPresetsDir() + "ChordTable";
	QDir().mkpath(dir);
	return dir;
}




void ChordTableEditor::openFile()
{
	const QString fileName = FileDialog::getOpenFileName(this, tr("Open chord table"), presetDir(),
		tr("Chord tables (*.ctd)"));
	if (fileName.isEmpty() || !confirm(tr("Open chord table"),
		tr("All chords of this project will be replaced, and their automation is lost. Continue?"))) { return; }

	if (Engine::chordTable()->loadFile(fileName)) { Engine::getSong()->setModified(); }
	else { QMessageBox::critical(this, tr("Open chord table"), tr("%1 contains no chord table.").arg(fileName)); }
}




void ChordTableEditor::saveFile()
{
	FileDialog dialog(this, tr("Save chord table"), presetDir(), tr("Chord tables (*.ctd)"));
	dialog.setAcceptMode(FileDialog::AcceptSave);
	dialog.setFileMode(FileDialog::AnyFile);
	dialog.setDefaultSuffix("ctd");
	if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) { return; }

	// Shows a message itself if it fails
	Engine::chordTable()->saveFile(dialog.selectedFiles().first());
}




void ChordTableEditor::resetTable()
{
	if (!confirm(tr("Reset chord table"),
		tr("All changes to the chords of this project will be lost, also their automation. Continue?"))) { return; }

	Engine::chordTable()->reset();
	Engine::getSong()->setModified();
}




void ChordTableEditor::addChord()
{
	const int index = Engine::chordTable()->addChord();
	m_freshChord = index;
	m_chordModel.setValue(index);
	Engine::getSong()->setModified();
	m_nameEdit->setFocus();
	m_nameEdit->selectAll();
}




void ChordTableEditor::cloneChord()
{
	const int index = Engine::chordTable()->cloneChord(m_chordModel.value());
	m_freshChord = index;
	m_chordModel.setValue(index);
	Engine::getSong()->setModified();
	m_nameEdit->setFocus();
	m_nameEdit->selectAll();
}




void ChordTableEditor::rememberOriginal()
{
	m_originalChord = m_chordModel.value();
	m_originalDocument.clear();
	QDomElement element = m_originalDocument.createElement("chord");
	m_originalDocument.appendChild(element);
	if (!Engine::chordTable()->saveChord(m_originalChord, m_originalDocument, element)) { m_originalChord = -1; }
}




bool ChordTableEditor::differsFromOriginal() const
{
	if (m_originalChord != m_chordModel.value()) { return false; }

	QDomDocument document;
	QDomElement element = document.createElement("chord");
	document.appendChild(element);
	Engine::chordTable()->saveChord(m_originalChord, document, element);
	// Only the notes count
	element.setAttribute("name", m_originalDocument.documentElement().attribute("name"));
	return document.toString() != m_originalDocument.toString();
}




void ChordTableEditor::addChordWithName()
{
	const auto table = Engine::chordTable();
	const int index = m_chordModel.value();
	const auto chord = table->chord(index);
	if (chord == nullptr) { return; }

	const QString name = m_nameEdit->text().trimmed();
	if (name.isEmpty() || name == chord->getName())
	{
		m_nameEdit->setText(chord->getName());
		return;
	}

	if (index == m_freshChord)
	{
		renameSelectedChord();
		return;
	}

	// The chord as it is now, with all changes since it was selected
	QDomDocument document;
	QDomElement current = document.createElement("chord");
	table->saveChord(index, document, current);
	const QString originalName = chord->getName();
	const bool changed = differsFromOriginal();

	m_changingChord = true;
	if (changed) { table->restoreChord(index, m_originalDocument.documentElement()); }
	const int newIndex = table->cloneChord(index);
	table->restoreChord(newIndex, current);
	table->renameChord(newIndex, name);
	m_changingChord = false;
	clearUndo();

	m_chordModel.setValue(newIndex);
	Engine::getSong()->setModified();
	m_learnStatus->setText(changed
		? tr("\"%1\" was added at the end of the list. \"%2\" is back as it was when you chose it.").arg(name, originalName)
		: tr("\"%1\" was added at the end of the list, as a copy of \"%2\".").arg(name, originalName));
}




void ChordTableEditor::renameSelectedChord()
{
	const auto table = Engine::chordTable();
	const auto chord = table->chord(m_chordModel.value());
	const QString name = m_nameEdit->text().trimmed();
	if (chord == nullptr) { return; }
	if (name.isEmpty() || name == chord->getName())
	{
		m_nameEdit->setText(chord->getName());
		return;
	}
	table->renameChord(m_chordModel.value(), name);
	Engine::getSong()->setModified();
	m_learnStatus->setText(tr("Renamed to \"%1\".").arg(name));
}




void ChordTableEditor::removeChord()
{
	if (!confirm(tr("Delete chord"), tr("Instruments which use this chord will use the first one instead. Continue?")))
	{
		return;
	}
	Engine::chordTable()->removeChord(m_chordModel.value());
	Engine::getSong()->setModified();
}




void ChordTableEditor::removeNote(int index)
{
	m_editingSelected = true;
	Engine::chordTable()->removeNote(m_chordModel.value(), index);
	m_editingSelected = false;
	Engine::getSong()->setModified();
}


void ChordTableEditor::setLearning(bool on)
{
	m_heldKeys.clear();
	m_learnedKeys.clear();
	m_learnButton->setText(on ? tr("Stop learning") : tr("Learn from MIDI"));

	if (!on)
	{
		if (m_midiListener) { m_midiListener->setListening(false); }
		return;
	}

	if (!m_midiListener) { m_midiListener = std::make_unique<MidiListener>(this); }
	if (!m_midiListener->hasInput())
	{
		m_learnStatus->setText(tr("No MIDI input was found. Connect a keyboard or choose the MIDI interface "
			"in Edit > Settings > MIDI, then try again."));
		m_learnButton->setChecked(false);
		return;
	}
	m_midiListener->setListening(true);
	m_learnStatus->setText(tr("Play the chord on your MIDI keyboard, all together or one key after the other. "
		"It is entered when all keys are released."));
}




void ChordTableEditor::learnKey(int key, bool pressed)
{
	if (!m_learnButton->isChecked()) { return; }

	if (pressed)
	{
		m_heldKeys.insert(key);
		if (std::find(m_learnedKeys.begin(), m_learnedKeys.end(), key) == m_learnedKeys.end())
		{
			m_learnedKeys.push_back(key);
		}
		m_learnStatus->setText(tr("Played: %1. Release all keys to enter the chord.").arg(learnedKeyNames()));
	}
	// Keys held down before learning started are ignored
	else if (m_heldKeys.erase(key) > 0 && m_heldKeys.empty())
	{
		finishLearning();
	}
}




QString ChordTableEditor::learnedKeyNames() const
{
	static const char* const names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	QStringList result;
	for (const int key : m_learnedKeys) { result << names[((key % 12) + 12) % 12]; }
	return result.join(" ");
}




void ChordTableEditor::finishLearning()
{
	const auto table = Engine::chordTable();
	const int index = m_chordModel.value();
	int leftOut = 0;
	const auto distances = ChordTable::distancesFromKeys(m_learnedKeys, &leftOut);
	const QString played = learnedKeyNames();
	m_learnButton->setChecked(false);

	QDomDocument document;
	QDomElement element = document.createElement("chord");
	if (distances.empty() || !table->saveChord(index, document, element)) { return; }

	m_changingChord = true;
	table->setChordKeys(index, distances);
	m_changingChord = false;
	Engine::getSong()->setModified();

	m_undoChord = index;
	m_undoDocument = document;
	m_undoElement = element;
	m_undoLearnButton->setEnabled(true);

	QStringList text;
	for (const int distance : distances) { text << QString::number(distance); }
	QString status = tr("Played: %1. Entered as %2.").arg(played, text.join(", "));
	if (leftOut > 0)
	{
		status += " " + tr("Left out %n key(s) more than %1 semitones above the C they count from.", nullptr, leftOut)
			.arg(ChordNote::MaxKeyDistance);
	}
	m_learnStatus->setText(status);
}




void ChordTableEditor::undoLearn()
{
	if (m_undoChord < 0) { return; }

	m_changingChord = true;
	const bool restored = Engine::chordTable()->restoreChord(m_undoChord, m_undoElement);
	m_changingChord = false;
	if (restored)
	{
		m_chordModel.setValue(m_undoChord);
		Engine::getSong()->setModified();
		m_learnStatus->setText(tr("The chord is back as it was."));
	}
	clearUndo();
}




void ChordTableEditor::clearUndo()
{
	m_undoChord = -1;
	m_undoDocument.clear();
	m_undoElement.clear();
	m_undoLearnButton->setEnabled(false);
}


namespace
{
//! The Play button plays this key: middle C, as LMMS counts it
constexpr int PreviewKey = Octave::Octave_4 + Key::C;
}




InstrumentTrack* ChordTableEditor::previewTrack() const
{
	if (m_previewTrack) { return m_previewTrack; }
	if (const auto window = InstrumentTrackView::topLevelInstrumentTrackWindow()) { return window->model(); }
	for (const auto track : Engine::getSong()->tracks())
	{
		if (const auto instrumentTrack = dynamic_cast<InstrumentTrack*>(track)) { return instrumentTrack; }
	}
	return nullptr;
}




void ChordTableEditor::updatePreviewLabel()
{
	const auto track = previewTrack();
	m_playChordButton->setEnabled(track != nullptr);
	m_playArpeggioButton->setEnabled(track != nullptr);
	if (track == nullptr)
	{
		m_previewLabel->setText(tr("No instrument to play on"));
		const QString toolTip = tr("Add an instrument track to the song to hear the chords.");
		m_playChordButton->setToolTip(toolTip);
		m_playArpeggioButton->setToolTip(toolTip);
		return;
	}

	m_previewLabel->setText(tr("On %1:").arg(track->name()));
	const QString common = tr("Click again to stop. While it plays, your changes are heard at once, also choosing "
		"another chord. The song is not changed. To play on another instrument, click \"Edit\" on its chord tab.");
	m_playChordButton->setToolTip(tr("Click to hear this chord stacked on \"%1\", from C4, with the range set on its "
		"stacking tab. Its arpeggio is held off meanwhile, so all notes sound together. %2").arg(track->name(), common));
	m_playArpeggioButton->setToolTip(tr("Click to hear this chord as an arpeggio on \"%1\", from C4, with the "
		"settings of its arpeggio tab (range, repeats, time, gate, direction, mode...). If its stacking is on, "
		"each arpeggio note is stacked, as in the song. %2").arg(track->name(), common));
}




void ChordTableEditor::clearPreviewChord(InstrumentTrack* track)
{
	if (track == nullptr) { return; }
	track->noteStacking().setPreviewChord(-1);
	track->arpeggio().setPreviewChord(-1);
	track->arpeggio().setPreviewOff(false);
}




void ChordTableEditor::play(bool on, bool arpeggio)
{
	auto button = arpeggio ? m_playArpeggioButton : m_playChordButton;
	button->setText(on ? tr("Stop") : (arpeggio ? tr("Play arpeggio") : tr("Play chord")));

	if (on)
	{
		// Only one plays at a time. This stops the other one, if it plays.
		(arpeggio ? m_playChordButton : m_playArpeggioButton)->setChecked(false);

		clearPreviewChord(m_previewedTrack);
		updatePreviewLabel();
		const auto track = previewTrack();
		if (track == nullptr)
		{
			button->setChecked(false);
			return;
		}

		m_playingArpeggio = arpeggio;
		if (arpeggio) { track->arpeggio().setPreviewChord(m_chordModel.value()); }
		else
		{
			track->arpeggio().setPreviewOff(true);
			track->noteStacking().setPreviewChord(m_chordModel.value());
		}

		++m_previewGeneration;
		m_previewedTrack = track;
		m_playingTrack = track;
		track->pianoModel()->handleKeyPress(PreviewKey);
		return;
	}

	// The other button stopped this one before starting, or this one never started
	if (!m_playingTrack || m_playingArpeggio != arpeggio) { return; }

	m_previewRefreshTimer->stop();
	const QPointer<InstrumentTrack> track = m_playingTrack;
	m_playingTrack = nullptr;
	track->pianoModel()->handleKeyRelease(PreviewKey);

	// The audio threads see the release a little later, and must not fall back to the track's own settings before
	const int generation = ++m_previewGeneration;
	QTimer::singleShot(250, this, [this, track, generation]
	{
		if (generation == m_previewGeneration) { clearPreviewChord(track); }
	});
}




void ChordTableEditor::refreshPreview()
{
	// The track was deleted, for example by opening another project
	if (!m_playingTrack)
	{
		m_playChordButton->setChecked(false);
		m_playArpeggioButton->setChecked(false);
		return;
	}

	const auto track = m_playingTrack.data();
	if (m_playingArpeggio)
	{
		// The arpeggio reads the chord for each of its notes, so the next one is already new
		track->arpeggio().setPreviewChord(m_chordModel.value());
		return;
	}

	// Stacked notes are made when the key is pressed, so press it again
	track->noteStacking().setPreviewChord(m_chordModel.value());
	track->pianoModel()->handleKeyRelease(PreviewKey);
	track->pianoModel()->handleKeyPress(PreviewKey);
}


} // namespace lmms::gui
