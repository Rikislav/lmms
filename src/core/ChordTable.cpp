/*
 * ChordTable.cpp - editable table of the chords and scales used by note
 *                  stacking, the arpeggiator and the piano roll
 *
 * Copyright (c) 2004-2014 Tobias Doerffel <tobydox/at/users.sourceforge.net>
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

#include "ChordTable.h"

#include <QDomElement>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <utility>

#include "AudioEngine.h"
#include "ComboBoxModel.h"
#include "ConfigManager.h"
#include "DataFile.h"
#include "Engine.h"
#include "lmms_math.h"
#include "Note.h"
#include "panning.h"
#include "volume.h"

namespace lmms
{

namespace
{

struct BuiltInChord
{
	const char* name;
	std::vector<int> keys;
};

// Projects refer to these chords by their position, so the order must not change
const std::vector<BuiltInChord> s_builtInChords = {
	{"octave", {0}},
	{"Major", {0, 4, 7}},
	{"Majb5", {0, 4, 6}},
	{"minor", {0, 3, 7}},
	{"minb5", {0, 3, 6}},
	{"sus2", {0, 2, 7}},
	{"sus4", {0, 5, 7}},
	{"aug", {0, 4, 8}},
	{"augsus4", {0, 5, 8}},
	{"tri", {0, 3, 6, 9}},
	{"6", {0, 4, 7, 9}},
	{"6sus4", {0, 5, 7, 9}},
	{"6add9", {0, 4, 7, 9, 14}},
	{"m6", {0, 3, 7, 9}},
	{"m6add9", {0, 3, 7, 9, 14}},
	{"7", {0, 4, 7, 10}},
	{"7sus4", {0, 5, 7, 10}},
	{"7#5", {0, 4, 8, 10}},
	{"7b5", {0, 4, 6, 10}},
	{"7#9", {0, 4, 7, 10, 15}},
	{"7b9", {0, 4, 7, 10, 13}},
	{"7#5#9", {0, 4, 8, 10, 15}},
	{"7#5b9", {0, 4, 8, 10, 13}},
	{"7b5b9", {0, 4, 6, 10, 13}},
	{"7add11", {0, 4, 7, 10, 17}},
	{"7add13", {0, 4, 7, 10, 21}},
	{"7#11", {0, 4, 7, 10, 18}},
	{"Maj7", {0, 4, 7, 11}},
	{"Maj7b5", {0, 4, 6, 11}},
	{"Maj7#5", {0, 4, 8, 11}},
	{"Maj7#11", {0, 4, 7, 11, 18}},
	{"Maj7add13", {0, 4, 7, 11, 21}},
	{"m7", {0, 3, 7, 10}},
	{"m7b5", {0, 3, 6, 10}},
	{"m7b9", {0, 3, 7, 10, 13}},
	{"m7add11", {0, 3, 7, 10, 17}},
	{"m7add13", {0, 3, 7, 10, 21}},
	{"m-Maj7", {0, 3, 7, 11}},
	{"m-Maj7add11", {0, 3, 7, 11, 17}},
	{"m-Maj7add13", {0, 3, 7, 11, 21}},
	{"9", {0, 4, 7, 10, 14}},
	{"9sus4", {0, 5, 7, 10, 14}},
	{"add9", {0, 4, 7, 14}},
	{"9#5", {0, 4, 8, 10, 14}},
	{"9b5", {0, 4, 6, 10, 14}},
	{"9#11", {0, 4, 7, 10, 14, 18}},
	{"9b13", {0, 4, 7, 10, 14, 20}},
	{"Maj9", {0, 4, 7, 11, 14}},
	{"Maj9sus4", {0, 5, 7, 11, 15}},
	{"Maj9#5", {0, 4, 8, 11, 14}},
	{"Maj9#11", {0, 4, 7, 11, 14, 18}},
	{"m9", {0, 3, 7, 10, 14}},
	{"madd9", {0, 3, 7, 14}},
	{"m9b5", {0, 3, 6, 10, 14}},
	{"m9-Maj7", {0, 3, 7, 11, 14}},
	{"11", {0, 4, 7, 10, 14, 17}},
	{"11b9", {0, 4, 7, 10, 13, 17}},
	{"Maj11", {0, 4, 7, 11, 14, 17}},
	{"m11", {0, 3, 7, 10, 14, 17}},
	{"m-Maj11", {0, 3, 7, 11, 14, 17}},
	{"13", {0, 4, 7, 10, 14, 21}},
	{"13#9", {0, 4, 7, 10, 15, 21}},
	{"13b9", {0, 4, 7, 10, 13, 21}},
	{"13b5b9", {0, 4, 6, 10, 13, 21}},
	{"Maj13", {0, 4, 7, 11, 14, 21}},
	{"m13", {0, 3, 7, 10, 14, 21}},
	{"m-Maj13", {0, 3, 7, 11, 14, 21}},
	{"Major", {0, 2, 4, 5, 7, 9, 11}},
	{"Harmonic minor", {0, 2, 3, 5, 7, 8, 11}},
	{"Melodic minor", {0, 2, 3, 5, 7, 9, 11}},
	{"Whole tone", {0, 2, 4, 6, 8, 10}},
	{"Diminished", {0, 2, 3, 5, 6, 8, 9, 11}},
	{"Major pentatonic", {0, 2, 4, 7, 9}},
	{"Minor pentatonic", {0, 3, 5, 7, 10}},
	{"Jap in sen", {0, 1, 5, 7, 10}},
	{"Major bebop", {0, 2, 4, 5, 7, 8, 9, 11}},
	{"Dominant bebop", {0, 2, 4, 5, 7, 9, 10, 11}},
	{"Blues", {0, 3, 5, 6, 7, 10}},
	{"Arabic", {0, 1, 4, 5, 7, 8, 11}},
	{"Enigmatic", {0, 1, 4, 6, 8, 10, 11}},
	{"Neopolitan", {0, 1, 3, 5, 7, 9, 11}},
	{"Neopolitan minor", {0, 1, 3, 5, 7, 8, 11}},
	{"Hungarian minor", {0, 2, 3, 6, 7, 8, 11}},
	{"Dorian", {0, 2, 3, 5, 7, 9, 10}},
	{"Phrygian", {0, 1, 3, 5, 7, 8, 10}},
	{"Lydian", {0, 2, 4, 6, 7, 9, 11}},
	{"Mixolydian", {0, 2, 4, 5, 7, 9, 10}},
	{"Aeolian", {0, 2, 3, 5, 7, 8, 10}},
	{"Locrian", {0, 1, 3, 5, 6, 8, 10}},
	{"Minor", {0, 2, 3, 5, 7, 8, 10}},
	{"Chromatic", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
	{"Half-Whole Diminished", {0, 1, 3, 4, 6, 7, 9, 10}},
	{"5", {0, 7}},
	{"Phrygian dominant", {0, 1, 4, 5, 7, 8, 10}},
	{"Persian", {0, 1, 4, 5, 6, 8, 11}},
};

} // namespace




ChordNote::ChordNote(Chord* parent) :
	Model(parent),
	m_keyModel(0, -MaxKeyDistance, MaxKeyDistance, this, tr("Key")),
	m_volumeModel(DefaultVolume, MinVolume, MaxVolume, 0.1f, this, tr("Volume")),
	m_panningModel(PanningCenter, PanningLeft, PanningRight, 0.1f, this, tr("Panning")),
	m_lengthModel(100.f, 1.f, 400.f, 1.f, this, tr("Length")),
	m_activeModel(true, this, tr("Active")),
	m_silencedModel(false, this, tr("Silenced")),
	m_randomModel(false, this, tr("Random")),
	m_bareModel(false, this, tr("Bare"))
{
}




void ChordNote::copyFrom(const ChordNote& other)
{
	m_keyModel.setInitValue(other.m_keyModel.value());
	m_volumeModel.setInitValue(other.m_volumeModel.value());
	m_panningModel.setInitValue(other.m_panningModel.value());
	m_lengthModel.setInitValue(other.m_lengthModel.value());
	m_activeModel.setInitValue(other.m_activeModel.value());
	m_silencedModel.setInitValue(other.m_silencedModel.value());
	m_randomModel.setInitValue(other.m_randomModel.value());
	m_bareModel.setInitValue(other.m_bareModel.value());
}




void ChordNote::saveSettings(QDomDocument& doc, QDomElement& element)
{
	m_keyModel.saveSettings(doc, element, "key");
	m_volumeModel.saveSettings(doc, element, "vol");
	m_panningModel.saveSettings(doc, element, "pan");
	m_lengthModel.saveSettings(doc, element, "len");
	m_activeModel.saveSettings(doc, element, "active");
	m_silencedModel.saveSettings(doc, element, "silenced");
	m_randomModel.saveSettings(doc, element, "rand");
	m_bareModel.saveSettings(doc, element, "bare");
}




void ChordNote::loadSettings(const QDomElement& element)
{
	m_keyModel.loadSettings(element, "key");
	m_volumeModel.loadSettings(element, "vol");
	m_panningModel.loadSettings(element, "pan");
	m_lengthModel.loadSettings(element, "len");
	m_activeModel.loadSettings(element, "active");
	m_silencedModel.loadSettings(element, "silenced");
	m_randomModel.loadSettings(element, "rand");
	m_bareModel.loadSettings(element, "bare");
}




ChordNote::Result ChordNote::applyTo(int baseKey, volume_t baseVolume, panning_t basePanning) const
{
	const bool random = m_randomModel.value();

	int key = m_keyModel.value();
	if (random) { key = fastRandInc(-std::abs(key), std::abs(key)); }
	key += baseKey;

	if (m_bareModel.value()) { return {key, baseVolume, basePanning}; }
	if (m_silencedModel.value()) { return {key, MinVolume, basePanning}; }

	const auto volume = std::lround(baseVolume * m_volumeModel.value() / 100.f);

	auto panning = std::lround(m_panningModel.value());
	if (random) { panning = fastRandInc(-std::abs(panning), std::abs(panning)); }
	panning += basePanning;

	return {
		key,
		static_cast<volume_t>(std::clamp<long>(volume, MinVolume, MaxVolume)),
		static_cast<panning_t>(std::clamp<long>(panning, PanningLeft, PanningRight))
	};
}




Chord::Chord(Model* parent, const QString& name) :
	Model(parent, name),
	m_name(name)
{
}




int Chord::activeSize() const
{
	return std::count_if(m_notes.begin(), m_notes.end(),
		[](const auto& note) { return note->m_activeModel.value(); });
}




const ChordNote* Chord::activeNote(int index) const
{
	for (const auto& note : m_notes)
	{
		if (note->m_activeModel.value() && index-- == 0) { return note.get(); }
	}
	return nullptr;
}




ChordNote* Chord::insertNote(int index)
{
	const auto it = m_notes.insert(m_notes.begin() + index, std::make_unique<ChordNote>(this));
	updateNoteNames();
	return it->get();
}




void Chord::setName(const QString& name)
{
	m_name = name;
	setDisplayName(name);
}




void Chord::updateNoteNames()
{
	for (int i = 0; i < size(); ++i)
	{
		m_notes[i]->setDisplayName(tr("Note %1").arg(i + 1));
	}
}




void Chord::saveSettings(QDomDocument& doc, QDomElement& element)
{
	element.setAttribute("name", m_name);
	for (const auto& note : m_notes)
	{
		QDomElement noteElement = doc.createElement("semitone");
		element.appendChild(noteElement);
		note->saveSettings(doc, noteElement);
	}
}




void Chord::loadSettings(const QDomElement& element)
{
	setName(element.attribute("name"));
	m_notes.clear();
	for (auto e = element.firstChildElement("semitone"); !e.isNull(); e = e.nextSiblingElement("semitone"))
	{
		m_notes.push_back(std::make_unique<ChordNote>(this));
		m_notes.back()->loadSettings(e);
	}
	updateNoteNames();
}




ChordTable::ChordTable() :
	Model(nullptr, tr("Chord table")),
	m_chords(builtInChords())
{
}




const Chord* ChordTable::chord(int index) const
{
	return index >= 0 && index < size() ? m_chords[index].get() : nullptr;
}




const Chord* ChordTable::findByName(const QString& name, bool isScale) const
{
	for (const auto& chord : m_chords)
	{
		if (chord->getName() == name && chord->isScale() == isScale) { return chord.get(); }
	}
	return nullptr;
}




int ChordTable::resolveIndex(int index, const QString& name) const
{
	const auto preferred = chord(index);
	if (preferred != nullptr && preferred->getName() == name) { return index; }

	const auto it = std::find_if(m_chords.begin(), m_chords.end(),
		[&name](const auto& chord) { return chord->getName() == name; });
	return it != m_chords.end() ? static_cast<int>(it - m_chords.begin()) : index;
}




void ChordTable::updateComboModel(ComboBoxModel& model, int removedChord) const
{
	int index = model.value();
	if (removedChord >= 0)
	{
		// If the selected chord itself is gone, fall back to the first one
		if (index == removedChord) { index = 0; }
		else if (index > removedChord) { --index; }
	}
	else if (model.size() > 0)
	{
		index = resolveIndex(index, model.currentText());
	}

	std::vector<QString> names;
	names.reserve(m_chords.size());
	for (const auto& chord : m_chords) { names.push_back(chord->getName()); }

	model.setItems(names);
	model.setValue(index);
}




void ChordTable::reset()
{
	replaceChords(builtInChords());
}




int ChordTable::addChord()
{
	auto chord = std::make_unique<Chord>(this, tr("New chord"));
	chord->insertNote(0);
	return appendChord(std::move(chord));
}




int ChordTable::cloneChord(int index)
{
	const auto source = chord(index);
	if (source == nullptr) { return -1; }

	auto copy = std::make_unique<Chord>(this, tr("%1 copy").arg(source->getName()));
	for (int i = 0; i < source->size(); ++i)
	{
		copy->insertNote(i)->copyFrom(*source->note(i));
	}
	return appendChord(std::move(copy));
}




int ChordTable::appendChord(std::unique_ptr<Chord> chord)
{
	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		m_chords.push_back(std::move(chord));
	}
	emit changed(-1);
	return size() - 1;
}




bool ChordTable::removeChord(int index)
{
	// The table must never be empty
	if (chord(index) == nullptr || size() == 1) { return false; }

	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		m_chords.erase(m_chords.begin() + index);
	}
	emit changed(index);
	return true;
}




void ChordTable::renameChord(int index, const QString& name)
{
	// Names are never read by the audio threads, so this needs no lock
	if (chord(index) == nullptr || m_chords[index]->getName() == name) { return; }
	m_chords[index]->setName(name);
	emit chordRenamed(index);
}




bool ChordTable::isValid(int chordIndex, int noteIndex) const
{
	const auto c = chord(chordIndex);
	return c != nullptr && noteIndex >= 0 && noteIndex < c->size();
}




void ChordTable::addNote(int chordIndex)
{
	if (chord(chordIndex) == nullptr) { return; }

	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		m_chords[chordIndex]->insertNote(m_chords[chordIndex]->size());
	}
	emit changed(-1);
}




void ChordTable::cloneNote(int chordIndex, int noteIndex)
{
	if (!isValid(chordIndex, noteIndex)) { return; }

	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		auto& chord = *m_chords[chordIndex];
		chord.insertNote(noteIndex + 1)->copyFrom(*chord.note(noteIndex));
	}
	emit changed(-1);
}




bool ChordTable::removeNote(int chordIndex, int noteIndex)
{
	if (!isValid(chordIndex, noteIndex)) { return false; }

	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		auto& chord = *m_chords[chordIndex];
		chord.m_notes.erase(chord.m_notes.begin() + noteIndex);
		chord.updateNoteNames();
	}
	emit changed(-1);
	return true;
}




std::vector<int> ChordTable::distancesFromKeys(std::vector<int> keys, int* leftOut)
{
	std::sort(keys.begin(), keys.end());
	keys.erase(std::unique(keys.begin(), keys.end()), keys.end());

	std::vector<int> distances;
	if (keys.empty())
	{
		if (leftOut != nullptr) { *leftOut = 0; }
		return distances;
	}

	// In MIDI, C is a multiple of 12
	const int lowest = keys.front();
	const int cBelow = lowest - ((lowest % KeysPerOctave) + KeysPerOctave) % KeysPerOctave;
	const int cAbove = cBelow == lowest ? lowest : cBelow + KeysPerOctave;
	// The lowest C played or between the keys, else the one below
	const int c = cAbove <= keys.back() ? cAbove : cBelow;
	for (const int key : keys)
	{
		const int distance = key - c;
		// Keys are at most 11 below that C, so only the upper limit matters
		if (distance > ChordNote::MaxKeyDistance) { break; }
		distances.push_back(distance);
	}
	if (leftOut != nullptr) { *leftOut = static_cast<int>(keys.size() - distances.size()); }
	return distances;
}




bool ChordTable::setChordKeys(int chordIndex, const std::vector<int>& distances)
{
	if (chord(chordIndex) == nullptr || distances.empty()) { return false; }

	std::vector<std::unique_ptr<ChordNote>> notes;
	for (const int distance : distances)
	{
		notes.push_back(std::make_unique<ChordNote>(m_chords[chordIndex].get()));
		notes.back()->m_keyModel.setInitValue(distance);
	}
	replaceNotes(chordIndex, std::move(notes));
	return true;
}




bool ChordTable::saveChord(int chordIndex, QDomDocument& doc, QDomElement& element) const
{
	if (chord(chordIndex) == nullptr) { return false; }
	m_chords[chordIndex]->saveSettings(doc, element);
	return true;
}




bool ChordTable::restoreChord(int chordIndex, const QDomElement& element)
{
	if (chord(chordIndex) == nullptr) { return false; }

	std::vector<std::unique_ptr<ChordNote>> notes;
	for (auto e = element.firstChildElement("semitone"); !e.isNull(); e = e.nextSiblingElement("semitone"))
	{
		notes.push_back(std::make_unique<ChordNote>(m_chords[chordIndex].get()));
		notes.back()->loadSettings(e);
	}
	if (notes.empty()) { return false; }

	auto& current = m_chords[chordIndex]->m_notes;
	if (notes.size() == current.size())
	{
		// Only values change, so the notes keep their automation
		for (std::size_t i = 0; i < notes.size(); ++i) { current[i]->copyFrom(*notes[i]); }
	}
	else { replaceNotes(chordIndex, std::move(notes)); }
	renameChord(chordIndex, element.attribute("name"));
	return true;
}




void ChordTable::replaceNotes(int chordIndex, std::vector<std::unique_ptr<ChordNote>> notes)
{
	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		auto& chord = *m_chords[chordIndex];
		// The old notes are deleted when this function returns, outside of the lock
		std::swap(chord.m_notes, notes);
		chord.updateNoteNames();
	}
	emit changed(-1);
}




bool ChordTable::loadFile(const QString& fileName)
{
	DataFile dataFile(fileName);
	if (dataFile.type() != DataFile::Type::ChordTable) { return false; }

	auto chords = readChords(dataFile.content());
	if (chords.empty()) { return false; }

	replaceChords(std::move(chords));
	return true;
}




bool ChordTable::saveFile(const QString& fileName)
{
	DataFile dataFile(DataFile::Type::ChordTable);
	saveSettings(dataFile, dataFile.content());
	return dataFile.writeFile(fileName);
}




void ChordTable::saveSettings(QDomDocument& doc, QDomElement& element)
{
	for (const auto& chord : m_chords)
	{
		QDomElement chordElement = doc.createElement("chord");
		element.appendChild(chordElement);
		chord->saveSettings(doc, chordElement);
	}
}




void ChordTable::loadSettings(const QDomElement& element)
{
	auto chords = readChords(element);
	if (!chords.empty()) { replaceChords(std::move(chords)); }
}




ChordTable::Chords ChordTable::builtInChords()
{
	Chords chords;
	for (const auto& [name, keys] : s_builtInChords)
	{
		auto chord = std::make_unique<Chord>(this, name);
		for (const int key : keys)
		{
			chord->insertNote(chord->size())->m_keyModel.setInitValue(key);
		}
		chords.push_back(std::move(chord));
	}

	// Further chords come from a file, as they also use volume and panning
	const QString fileName = ConfigManager::inst()->factoryPresetsDir() + "ChordTable/Patterns.ctd";
	if (QFileInfo::exists(fileName))
	{
		DataFile dataFile(fileName);
		for (auto& chord : readChords(dataFile.content())) { chords.push_back(std::move(chord)); }
	}

	return chords;
}




ChordTable::Chords ChordTable::readChords(const QDomElement& element)
{
	Chords chords;
	for (auto e = element.firstChildElement("chord"); !e.isNull(); e = e.nextSiblingElement("chord"))
	{
		chords.push_back(std::make_unique<Chord>(this, QString()));
		chords.back()->loadSettings(e);
	}
	return chords;
}




void ChordTable::replaceChords(Chords chords)
{
	emit aboutToChange();
	{
		const auto guard = Engine::audioEngine()->requestChangesGuard();
		m_chords = std::move(chords);
	}
	emit changed(-1);
}


} // namespace lmms
