/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "countries/countries_instance.h"

#include "base/qt/qt_common_adapters.h"
#include "base/qt/qt_string_view.h"
#include <QHash>


namespace Countries {
namespace {

auto SingleInstance = CountriesInstance();

const std::array<Info, 231> FallbackList = { {
	{ "Andorra", "AD", "", { CallingCodeInfo{ "376", {}, { "XX XX XX" } } }, false },
	{ "United Arab Emirates", "AE", "", { CallingCodeInfo{ "971", {}, { "XX XXX XXXX" } } }, false },
	{ "Afghanistan", "AF", "", { CallingCodeInfo{ "93", {}, { "XXX XXX XXX" } } }, false },
	{ "Antigua & Barbuda", "AG", "", { CallingCodeInfo{ "1268", {}, { "XXX XXXX" } } }, false },
	{ "Anguilla", "AI", "", { CallingCodeInfo{ "1264", {}, { "XXX XXXX" } } }, false },
	{ "Albania", "AL", "", { CallingCodeInfo{ "355", {}, { "XX XXX XXXX" } } }, false },
	{ "Armenia", "AM", "", { CallingCodeInfo{ "374", {}, { "XX XXX XXX" } } }, false },
	{ "Angola", "AO", "", { CallingCodeInfo{ "244", {}, { "XXX XXX XXX" } } }, false },
	{ "Argentina", "AR", "", { CallingCodeInfo{ "54", {}, {} } }, false },
	{ "American Samoa", "AS", "", { CallingCodeInfo{ "1684", {}, { "XXX XXXX" } } }, false },
	{ "Austria", "AT", "", { CallingCodeInfo{ "43", {}, { "X XXXXXXXX" } } }, false },
	{ "Australia", "AU", "", { CallingCodeInfo{ "61", {}, { "X XXXX XXXX" } } }, false },
	{ "Aruba", "AW", "", { CallingCodeInfo{ "297", {}, { "XXX XXXX" } } }, false },
	{ "Azerbaijan", "AZ", "", { CallingCodeInfo{ "994", {}, { "XX XXX XXXX" } } }, false },
	{ "Bosnia & Herzegovina", "BA", "", { CallingCodeInfo{ "387", {}, { "XX XXX XXX" } } }, false },
	{ "Barbados", "BB", "", { CallingCodeInfo{ "1246", {}, { "XXX XXXX" } } }, false },
	{ "Bangladesh", "BD", "", { CallingCodeInfo{ "880", {}, { "XX XXX XXX" } } }, false },
	{ "Belgium", "BE", "", { CallingCodeInfo{ "32", {}, { "XXX XX XX XX" } } }, false },
	{ "Burkina Faso", "BF", "", { CallingCodeInfo{ "226", {}, { "XX XX XX XX" } } }, false },
	{ "Bulgaria", "BG", "", { CallingCodeInfo{ "359", {}, {} } }, false },
	{ "Bahrain", "BH", "", { CallingCodeInfo{ "973", {}, { "XXXX XXXX" } } }, false },
	{ "Burundi", "BI", "", { CallingCodeInfo{ "257", {}, { "XX XX XXXX" } } }, false },
	{ "Benin", "BJ", "", { CallingCodeInfo{ "229", {}, { "XX XXX XXX" } } }, false },
	{ "Bermuda", "BM", "", { CallingCodeInfo{ "1441", {}, { "XXX XXXX" } } }, false },
	{ "Brunei Darussalam", "BN", "", { CallingCodeInfo{ "673", {}, { "XXX XXXX" } } }, false },
	{ "Bolivia", "BO", "", { CallingCodeInfo{ "591", {}, { "X XXX XXXX" } } }, false },
	{ "Bonaire, Sint Eustatius & Saba", "BQ", "", { CallingCodeInfo{ "599", {}, {} } }, false },
	{ "Brazil", "BR", "", { CallingCodeInfo{ "55", {}, { "XX XXXXX XXXX" } } }, false },
	{ "Bahamas", "BS", "", { CallingCodeInfo{ "1242", {}, { "XXX XXXX" } } }, false },
	{ "Bhutan", "BT", "", { CallingCodeInfo{ "975", {}, { "XX XXX XXX" } } }, false },
	{ "Botswana", "BW", "", { CallingCodeInfo{ "267", {}, { "XX XXX XXX" } } }, false },
	{ "Belarus", "BY", "", { CallingCodeInfo{ "375", {}, { "XX XXX XXXX" } } }, false },
	{ "Belize", "BZ", "", { CallingCodeInfo{ "501", {}, {} } }, false },
	{ "Canada", "CA", "", { CallingCodeInfo{ "1", { "403" }, { "XXX XXX XXXX" } } }, false },
	{ "Congo (Dem. Rep.)", "CD", "", { CallingCodeInfo{ "243", {}, { "XX XXX XXXX" } } }, false },
	{ "Central African Rep.", "CF", "", { CallingCodeInfo{ "236", {}, { "XX XX XX XX" } } }, false },
	{ "Congo (Rep.)", "CG", "", { CallingCodeInfo{ "242", {}, { "XX XXX XXXX" } } }, false },
	{ "Switzerland", "CH", "", { CallingCodeInfo{ "41", {}, { "XX XXX XXXX" } } }, false },
	{ "Côte d'Ivoire", "CI", "", { CallingCodeInfo{ "225", {}, { "XX XX XX XXXX" } } }, false },
	{ "Cook Islands", "CK", "", { CallingCodeInfo{ "682", {}, {} } }, false },
	{ "Chile", "CL", "", { CallingCodeInfo{ "56", {}, { "X XXXX XXXX" } } }, false },
	{ "Cameroon", "CM", "", { CallingCodeInfo{ "237", {}, { "XXXX XXXX" } } }, false },
	{ "China", "CN", "", { CallingCodeInfo{ "86", {}, { "XXX XXXX XXXX" } } }, false },
	{ "Colombia", "CO", "", { CallingCodeInfo{ "57", {}, { "XXX XXX XXXX" } } }, false },
	{ "Costa Rica", "CR", "", { CallingCodeInfo{ "506", {}, { "XXXX XXXX" } } }, false },
	{ "Cuba", "CU", "", { CallingCodeInfo{ "53", {}, { "X XXX XXXX" } } }, false },
	{ "Cape Verde", "CV", "", { CallingCodeInfo{ "238", {}, { "XXX XXXX" } } }, false },
	{ "Curaçao", "CW", "", { CallingCodeInfo{ "599", { "9" }, {} } }, false },
	{ "Cyprus", "CY", "", { CallingCodeInfo{ "357", {}, { "XXXX XXXX" } } }, false },
	{ "Czech Republic", "CZ", "", { CallingCodeInfo{ "420", {}, { "XXX XXX XXX" } } }, false },
	{ "Germany", "DE", "", { CallingCodeInfo{ "49", {}, { "XXXX XXXXXXX" } } }, false },
	{ "Djibouti", "DJ", "", { CallingCodeInfo{ "253", {}, { "XX XX XX XX" } } }, false },
	{ "Denmark", "DK", "", { CallingCodeInfo{ "45", {}, { "XXXX XXXX" } } }, false },
	{ "Dominica", "DM", "", { CallingCodeInfo{ "1767", {}, { "XXX XXXX" } } }, false },
	{ "Dominican Rep.", "DO", "", { CallingCodeInfo{ "1809", {}, { "XXX XXXX" } } }, false },
	{ "Algeria", "DZ", "", { CallingCodeInfo{ "213", {}, { "XXX XX XX XX" } } }, false },
	{ "Ecuador", "EC", "", { CallingCodeInfo{ "593", {}, { "XX XXX XXXX" } } }, false },
	{ "Estonia", "EE", "", { CallingCodeInfo{ "372", {}, { "XXXX XXXX" } } }, false },
	{ "Egypt", "EG", "", { CallingCodeInfo{ "20", {}, { "XX XXXX XXXX" } } }, false },
	{ "Eritrea", "ER", "", { CallingCodeInfo{ "291", {}, { "X XXX XXX" } } }, false },
	{ "Spain", "ES", "", { CallingCodeInfo{ "34", {}, { "XXX XXX XXX" } } }, false },
	{ "Ethiopia", "ET", "", { CallingCodeInfo{ "251", {}, { "XX XXX XXXX" } } }, false },
	{ "Finland", "FI", "", { CallingCodeInfo{ "358", {}, {} } }, false },
	{ "Fiji", "FJ", "", { CallingCodeInfo{ "679", {}, { "XXX XXXX" } } }, false },
	{ "Falkland Islands", "FK", "", { CallingCodeInfo{ "500", {}, {} } }, false },
	{ "Micronesia", "FM", "", { CallingCodeInfo{ "691", {}, {} } }, false },
	{ "Faroe Islands", "FO", "", { CallingCodeInfo{ "298", {}, { "XXX XXX" } } }, false },
	{ "France", "FR", "", { CallingCodeInfo{ "33", {}, { "X XX XX XX XX" } } }, false },
	{ "Gabon", "GA", "", { CallingCodeInfo{ "241", {}, { "X XX XX XX" } } }, false },
	{ "United Kingdom", "GB", "", { CallingCodeInfo{ "44", {}, { "XXXX XXXXXX" } } }, false },
	{ "Grenada", "GD", "", { CallingCodeInfo{ "1473", {}, { "XXX XXXX" } } }, false },
	{ "Georgia", "GE", "", { CallingCodeInfo{ "995", {}, { "XXX XXX XXX" } } }, false },
	{ "French Guiana", "GF", "", { CallingCodeInfo{ "594", {}, {} } }, false },
	{ "Ghana", "GH", "", { CallingCodeInfo{ "233", {}, { "XX XXX XXXX" } } }, false },
	{ "Gibraltar", "GI", "", { CallingCodeInfo{ "350", {}, { "XXXX XXXX" } } }, false },
	{ "Greenland", "GL", "", { CallingCodeInfo{ "299", {}, { "XXX XXX" } } }, false },
	{ "Gambia", "GM", "", { CallingCodeInfo{ "220", {}, { "XXX XXXX" } } }, false },
	{ "Guinea", "GN", "", { CallingCodeInfo{ "224", {}, { "XXX XXX XXX" } } }, false },
	{ "Guadeloupe", "GP", "", { CallingCodeInfo{ "590", {}, { "XXX XX XX XX" } } }, false },
	{ "Equatorial Guinea", "GQ", "", { CallingCodeInfo{ "240", {}, { "XXX XXX XXX" } } }, false },
	{ "Greece", "GR", "", { CallingCodeInfo{ "30", {}, { "XXX XXX XXXX" } } }, false },
	{ "Guatemala", "GT", "", { CallingCodeInfo{ "502", {}, { "X XXX XXXX" } } }, false },
	{ "Guam", "GU", "", { CallingCodeInfo{ "1671", {}, { "XXX XXXX" } } }, false },
	{ "Guinea-Bissau", "GW", "", { CallingCodeInfo{ "245", {}, { "XXX XXXX" } } }, false },
	{ "Guyana", "GY", "", { CallingCodeInfo{ "592", {}, {} } }, false },
	{ "Hong Kong", "HK", "", { CallingCodeInfo{ "852", {}, { "X XXX XXXX" } } }, false },
	{ "Honduras", "HN", "", { CallingCodeInfo{ "504", {}, { "XXXX XXXX" } } }, false },
	{ "Croatia", "HR", "", { CallingCodeInfo{ "385", {}, { "XX XXX XXX" } } }, false },
	{ "Haiti", "HT", "", { CallingCodeInfo{ "509", {}, { "XXXX XXXX" } } }, false },
	{ "Hungary", "HU", "", { CallingCodeInfo{ "36", {}, { "XXX XXX XXX" } } }, false },
	{ "Indonesia", "ID", "", { CallingCodeInfo{ "62", {}, { "XXX XXXXXX" } } }, false },
	{ "Ireland", "IE", "", { CallingCodeInfo{ "353", {}, { "XX XXX XXXX" } } }, false },
	{ "Israel", "IL", "", { CallingCodeInfo{ "972", {}, { "XX XXX XXXX" } } }, false },
	{ "India", "IN", "", { CallingCodeInfo{ "91", {}, { "XXXXX XXXXX" } } }, false },
	{ "Diego Garcia", "IO", "", { CallingCodeInfo{ "246", {}, { "XXX XXXX" } } }, false },
	{ "Iraq", "IQ", "", { CallingCodeInfo{ "964", {}, { "XXX XXX XXXX" } } }, false },
	{ "Iran", "IR", "", { CallingCodeInfo{ "98", {}, { "XXX XXX XXXX" } } }, false },
	{ "Iceland", "IS", "", { CallingCodeInfo{ "354", {}, { "XXX XXXX" } } }, false },
	{ "Italy", "IT", "", { CallingCodeInfo{ "39", {}, { "XXX XXX XXX" } } }, false },
	{ "Jamaica", "JM", "", { CallingCodeInfo{ "1876", {}, { "XXX XXXX" } } }, false },
	{ "Jordan", "JO", "", { CallingCodeInfo{ "962", {}, { "X XXXX XXXX" } } }, false },
	{ "Japan", "JP", "", { CallingCodeInfo{ "81", {}, { "XX XXXX XXXX" } } }, false },
	{ "Kenya", "KE", "", { CallingCodeInfo{ "254", {}, { "XXX XXX XXX" } } }, false },
	{ "Kyrgyzstan", "KG", "", { CallingCodeInfo{ "996", {}, { "XXX XXXXXX" } } }, false },
	{ "Cambodia", "KH", "", { CallingCodeInfo{ "855", {}, { "XX XXX XXX" } } }, false },
	{ "Kiribati", "KI", "", { CallingCodeInfo{ "686", {}, { "XXXX XXXX" } } }, false },
	{ "Comoros", "KM", "", { CallingCodeInfo{ "269", {}, { "XXX XXXX" } } }, false },
	{ "Saint Kitts & Nevis", "KN", "", { CallingCodeInfo{ "1869", {}, { "XXX XXXX" } } }, false },
	{ "North Korea", "KP", "", { CallingCodeInfo{ "850", {}, {} } }, false },
	{ "South Korea", "KR", "", { CallingCodeInfo{ "82", {}, { "XX XXXX XXX" } } }, false },
	{ "Kuwait", "KW", "", { CallingCodeInfo{ "965", {}, { "XXXX XXXX" } } }, false },
	{ "Cayman Islands", "KY", "", { CallingCodeInfo{ "1345", {}, { "XXX XXXX" } } }, false },
	{ "Kazakhstan", "KZ", "", { CallingCodeInfo{ "7", { "6" }, { "XXX XXX XX XX" } } }, false },
	{ "Laos", "LA", "", { CallingCodeInfo{ "856", {}, { "XX XX XXX XXX" } } }, false },
	{ "Lebanon", "LB", "", { CallingCodeInfo{ "961", {}, { "XX XXX XXX" } } }, false },
	{ "Saint Lucia", "LC", "", { CallingCodeInfo{ "1758", {}, { "XXX XXXX" } } }, false },
	{ "Liechtenstein", "LI", "", { CallingCodeInfo{ "423", {}, { "XXX XXXX" } } }, false },
	{ "Sri Lanka", "LK", "", { CallingCodeInfo{ "94", {}, { "XX XXX XXXX" } } }, false },
	{ "Liberia", "LR", "", { CallingCodeInfo{ "231", {}, { "XX XXX XXXX" } } }, false },
	{ "Lesotho", "LS", "", { CallingCodeInfo{ "266", {}, { "XX XXX XXX" } } }, false },
	{ "Lithuania", "LT", "", { CallingCodeInfo{ "370", {}, { "XXX XXXXX" } } }, false },
	{ "Luxembourg", "LU", "", { CallingCodeInfo{ "352", {}, { "XXX XXX XXX" } } }, false },
	{ "Latvia", "LV", "", { CallingCodeInfo{ "371", {}, { "XXX XXXXX" } } }, false },
	{ "Libya", "LY", "", { CallingCodeInfo{ "218", {}, { "XX XXX XXXX" } } }, false },
	{ "Morocco", "MA", "", { CallingCodeInfo{ "212", {}, { "XX XXX XXXX" } } }, false },
	{ "Monaco", "MC", "", { CallingCodeInfo{ "377", {}, { "XXXX XXXX" } } }, false },
	{ "Moldova", "MD", "", { CallingCodeInfo{ "373", {}, { "XX XXX XXX" } } }, false },
	{ "Montenegro", "ME", "", { CallingCodeInfo{ "382", {}, {} } }, false },
	{ "Madagascar", "MG", "", { CallingCodeInfo{ "261", {}, { "XX XX XXX XX" } } }, false },
	{ "Marshall Islands", "MH", "", { CallingCodeInfo{ "692", {}, {} } }, false },
	{ "North Macedonia", "MK", "", { CallingCodeInfo{ "389", {}, { "XX XXX XXX" } } }, false },
	{ "Mali", "ML", "", { CallingCodeInfo{ "223", {}, { "XXXX XXXX" } } }, false },
	{ "Myanmar", "MM", "", { CallingCodeInfo{ "95", {}, {} } }, false },
	{ "Mongolia", "MN", "", { CallingCodeInfo{ "976", {}, { "XX XX XXXX" } } }, false },
	{ "Macau", "MO", "", { CallingCodeInfo{ "853", {}, { "XXXX XXXX" } } }, false },
	{ "Northern Mariana Islands", "MP", "", { CallingCodeInfo{ "1670", {}, { "XXX XXXX" } } }, false },
	{ "Martinique", "MQ", "", { CallingCodeInfo{ "596", {}, {} } }, false },
	{ "Mauritania", "MR", "", { CallingCodeInfo{ "222", {}, { "XXXX XXXX" } } }, false },
	{ "Montserrat", "MS", "", { CallingCodeInfo{ "1664", {}, { "XXX XXXX" } } }, false },
	{ "Malta", "MT", "", { CallingCodeInfo{ "356", {}, { "XX XX XX XX" } } }, false },
	{ "Mauritius", "MU", "", { CallingCodeInfo{ "230", {}, { "XXXX XXXX" } } }, false },
	{ "Maldives", "MV", "", { CallingCodeInfo{ "960", {}, { "XXX XXXX" } } }, false },
	{ "Malawi", "MW", "", { CallingCodeInfo{ "265", {}, { "XX XXX XXXX" } } }, false },
	{ "Mexico", "MX", "", { CallingCodeInfo{ "52", {}, {} } }, false },
	{ "Malaysia", "MY", "", { CallingCodeInfo{ "60", {}, { "XX XXXX XXXX" } } }, false },
	{ "Mozambique", "MZ", "", { CallingCodeInfo{ "258", {}, { "XX XXX XXXX" } } }, false },
	{ "Namibia", "NA", "", { CallingCodeInfo{ "264", {}, { "XX XXX XXXX" } } }, false },
	{ "New Caledonia", "NC", "", { CallingCodeInfo{ "687", {}, {} } }, false },
	{ "Niger", "NE", "", { CallingCodeInfo{ "227", {}, { "XX XX XX XX" } } }, false },
	{ "Norfolk Island", "NF", "", { CallingCodeInfo{ "672", {}, {} } }, false },
	{ "Nigeria", "NG", "", { CallingCodeInfo{ "234", {}, { "XX XXXX XXXX" } } }, false },
	{ "Nicaragua", "NI", "", { CallingCodeInfo{ "505", {}, { "XXXX XXXX" } } }, false },
	{ "Netherlands", "NL", "", { CallingCodeInfo{ "31", {}, { "X XX XX XX XX" } } }, false },
	{ "Norway", "NO", "", { CallingCodeInfo{ "47", {}, { "XXXX XXXX" } } }, false },
	{ "Nepal", "NP", "", { CallingCodeInfo{ "977", {}, { "XX XXXX XXXX" } } }, false },
	{ "Nauru", "NR", "", { CallingCodeInfo{ "674", {}, {} } }, false },
	{ "Niue", "NU", "", { CallingCodeInfo{ "683", {}, {} } }, false },
	{ "New Zealand", "NZ", "", { CallingCodeInfo{ "64", {}, { "XXXX XXXX" } } }, false },
	{ "Oman", "OM", "", { CallingCodeInfo{ "968", {}, { "XXXX XXXX" } } }, false },
	{ "Panama", "PA", "", { CallingCodeInfo{ "507", {}, { "XXXX XXXX" } } }, false },
	{ "Peru", "PE", "", { CallingCodeInfo{ "51", {}, { "XXX XXX XXX" } } }, false },
	{ "French Polynesia", "PF", "", { CallingCodeInfo{ "689", {}, {} } }, false },
	{ "Papua New Guinea", "PG", "", { CallingCodeInfo{ "675", {}, {} } }, false },
	{ "Philippines", "PH", "", { CallingCodeInfo{ "63", {}, { "XXX XXX XXXX" } } }, false },
	{ "Pakistan", "PK", "", { CallingCodeInfo{ "92", {}, { "XXX XXX XXXX" } } }, false },
	{ "Poland", "PL", "", { CallingCodeInfo{ "48", {}, { "XXX XXX XXX" } } }, false },
	{ "Saint Pierre & Miquelon", "PM", "", { CallingCodeInfo{ "508", {}, {} } }, false },
	{ "Puerto Rico", "PR", "", { CallingCodeInfo{ "1787", {}, { "XXX XXXX" } } }, false },
	{ "Palestine", "PS", "", { CallingCodeInfo{ "970", {}, { "XXX XX XXXX" } } }, false },
	{ "Portugal", "PT", "", { CallingCodeInfo{ "351", {}, { "XXX XXX XXX" } } }, false },
	{ "Palau", "PW", "", { CallingCodeInfo{ "680", {}, {} } }, false },
	{ "Paraguay", "PY", "", { CallingCodeInfo{ "595", {}, { "XXX XXX XXX" } } }, false },
	{ "Qatar", "QA", "", { CallingCodeInfo{ "974", {}, { "XX XXX XXX" } } }, false },
	{ "Réunion", "RE", "", { CallingCodeInfo{ "262", {}, { "XXX XXX XXX" } } }, false },
	{ "Romania", "RO", "", { CallingCodeInfo{ "40", {}, { "XXX XXX XXX" } } }, false },
	{ "Serbia", "RS", "", { CallingCodeInfo{ "381", {}, { "XX XXX XXXX" } } }, false },
	{ "Russian Federation", "RU", "", { CallingCodeInfo{ "7", {}, { "XXX XXX XXXX" } } }, false },
	{ "Rwanda", "RW", "", { CallingCodeInfo{ "250", {}, { "XXX XXX XXX" } } }, false },
	{ "Saudi Arabia", "SA", "", { CallingCodeInfo{ "966", {}, { "XX XXX XXXX" } } }, false },
	{ "Solomon Islands", "SB", "", { CallingCodeInfo{ "677", {}, {} } }, false },
	{ "Seychelles", "SC", "", { CallingCodeInfo{ "248", {}, { "X XX XX XX" } } }, false },
	{ "Sudan", "SD", "", { CallingCodeInfo{ "249", {}, { "XX XXX XXXX" } } }, false },
	{ "Sweden", "SE", "", { CallingCodeInfo{ "46", {}, { "XX XXX XXXX" } } }, false },
	{ "Singapore", "SG", "", { CallingCodeInfo{ "65", {}, { "XXXX XXXX" } } }, false },
	{ "Saint Helena", "SH", "", { CallingCodeInfo{ "247", {}, {} } }, false },
	{ "Slovenia", "SI", "", { CallingCodeInfo{ "386", {}, { "XX XXX XXX" } } }, false },
	{ "Slovakia", "SK", "", { CallingCodeInfo{ "421", {}, { "XXX XXX XXX" } } }, false },
	{ "Sierra Leone", "SL", "", { CallingCodeInfo{ "232", {}, { "XX XXX XXX" } } }, false },
	{ "San Marino", "SM", "", { CallingCodeInfo{ "378", {}, { "XXX XXX XXXX" } } }, false },
	{ "Senegal", "SN", "", { CallingCodeInfo{ "221", {}, { "XX XXX XXXX" } } }, false },
	{ "Somalia", "SO", "", { CallingCodeInfo{ "252", {}, { "XX XXX XXX" } } }, false },
	{ "Suriname", "SR", "", { CallingCodeInfo{ "597", {}, { "XXX XXXX" } } }, false },
	{ "South Sudan", "SS", "", { CallingCodeInfo{ "211", {}, { "XX XXX XXXX" } } }, false },
	{ "São Tomé & Príncipe", "ST", "", { CallingCodeInfo{ "239", {}, { "XX XXXXX" } } }, false },
	{ "El Salvador", "SV", "", { CallingCodeInfo{ "503", {}, { "XXXX XXXX" } } }, false },
	{ "Sint Maarten", "SX", "", { CallingCodeInfo{ "1721", {}, { "XXX XXXX" } } }, false },
	{ "Syria", "SY", "", { CallingCodeInfo{ "963", {}, { "XXX XXX XXX" } } }, false },
	{ "Eswatini", "SZ", "", { CallingCodeInfo{ "268", {}, { "XXXX XXXX" } } }, false },
	{ "Turks & Caicos Islands", "TC", "", { CallingCodeInfo{ "1649", {}, { "XXX XXXX" } } }, false },
	{ "Chad", "TD", "", { CallingCodeInfo{ "235", {}, { "XX XX XX XX" } } }, false },
	{ "Togo", "TG", "", { CallingCodeInfo{ "228", {}, { "XX XXX XXX" } } }, false },
	{ "Thailand", "TH", "", { CallingCodeInfo{ "66", {}, { "X XXXX XXXX" } } }, false },
	{ "Tajikistan", "TJ", "", { CallingCodeInfo{ "992", {}, { "XX XXX XXXX" } } }, false },
	{ "Tokelau", "TK", "", { CallingCodeInfo{ "690", {}, {} } }, false },
	{ "Timor-Leste", "TL", "", { CallingCodeInfo{ "670", {}, {} } }, false },
	{ "Turkmenistan", "TM", "", { CallingCodeInfo{ "993", {}, { "XX XXXXXX" } } }, false },
	{ "Tunisia", "TN", "", { CallingCodeInfo{ "216", {}, { "XX XXX XXX" } } }, false },
	{ "Tonga", "TO", "", { CallingCodeInfo{ "676", {}, {} } }, false },
	{ "Turkey", "TR", "", { CallingCodeInfo{ "90", {}, { "XXX XXX XXXX" } } }, false },
	{ "Trinidad & Tobago", "TT", "", { CallingCodeInfo{ "1868", {}, { "XXX XXXX" } } }, false },
	{ "Tuvalu", "TV", "", { CallingCodeInfo{ "688", {}, {} } }, false },
	{ "Taiwan", "TW", "", { CallingCodeInfo{ "886", {}, { "XXX XXX XXX" } } }, false },
	{ "Tanzania", "TZ", "", { CallingCodeInfo{ "255", {}, { "XX XXX XXXX" } } }, false },
	{ "Ukraine", "UA", "", { CallingCodeInfo{ "380", {}, { "XX XXX XX XX" } } }, false },
	{ "Uganda", "UG", "", { CallingCodeInfo{ "256", {}, { "XX XXX XXXX" } } }, false },
	{ "USA", "US", "United States of America", { CallingCodeInfo{ "1", {}, { "XXX XXX XXXX" } } }, false },
	{ "Uruguay", "UY", "", { CallingCodeInfo{ "598", {}, { "X XXX XXXX" } } }, false },
	{ "Uzbekistan", "UZ", "", { CallingCodeInfo{ "998", {}, { "XX XXX XX XX" } } }, false },
	{ "Saint Vincent & the Grenadines", "VC", "", { CallingCodeInfo{ "1784", {}, { "XXX XXXX" } } }, false },
	{ "Venezuela", "VE", "", { CallingCodeInfo{ "58", {}, { "XXX XXX XXXX" } } }, false },
	{ "British Virgin Islands", "VG", "", { CallingCodeInfo{ "1284", {}, { "XXX XXXX" } } }, false },
	{ "US Virgin Islands", "VI", "", { CallingCodeInfo{ "1340", {}, { "XXX XXXX" } } }, false },
	{ "Vietnam", "VN", "", { CallingCodeInfo{ "84", {}, {} } }, false },
	{ "Vanuatu", "VU", "", { CallingCodeInfo{ "678", {}, {} } }, false },
	{ "Wallis & Futuna", "WF", "", { CallingCodeInfo{ "681", {}, {} } }, false },
	{ "Samoa", "WS", "", { CallingCodeInfo{ "685", {}, {} } }, false },
	{ "Kosovo", "XK", "", { CallingCodeInfo{ "383", {}, { "XXXX XXXX" } } }, false },
	{ "Yemen", "YE", "", { CallingCodeInfo{ "967", {}, { "XXX XXX XXX" } } }, false },
	{ "South Africa", "ZA", "", { CallingCodeInfo{ "27", {}, { "XX XXX XXXX" } } }, false },
	{ "Zambia", "ZM", "", { CallingCodeInfo{ "260", {}, { "XX XXX XXXX" } } }, false },
	{ "Zimbabwe", "ZW", "", { CallingCodeInfo{ "263", {}, { "XX XXX XXXX" } } }, false },
} };

} // namespace

namespace {

const QHash<QString, QString> &ZhCountryNames() {
	static const auto map = QHash<QString, QString>{
		{ QStringLiteral("AC"), QStringLiteral("阿森松岛") },
		{ QStringLiteral("AD"), QStringLiteral("安道尔") },
		{ QStringLiteral("AE"), QStringLiteral("阿拉伯联合酋长国") },
		{ QStringLiteral("AF"), QStringLiteral("阿富汗") },
		{ QStringLiteral("AG"), QStringLiteral("安提瓜和巴布达") },
		{ QStringLiteral("AI"), QStringLiteral("安圭拉") },
		{ QStringLiteral("AL"), QStringLiteral("阿尔巴尼亚") },
		{ QStringLiteral("AM"), QStringLiteral("亚美尼亚") },
		{ QStringLiteral("AO"), QStringLiteral("安哥拉") },
		{ QStringLiteral("AQ"), QStringLiteral("南极洲") },
		{ QStringLiteral("AR"), QStringLiteral("阿根廷") },
		{ QStringLiteral("AS"), QStringLiteral("美属萨摩亚") },
		{ QStringLiteral("AT"), QStringLiteral("奥地利") },
		{ QStringLiteral("AU"), QStringLiteral("澳大利亚") },
		{ QStringLiteral("AW"), QStringLiteral("阿鲁巴") },
		{ QStringLiteral("AX"), QStringLiteral("奥兰群岛") },
		{ QStringLiteral("AZ"), QStringLiteral("阿塞拜疆") },
		{ QStringLiteral("BA"), QStringLiteral("波斯尼亚和黑塞哥维那") },
		{ QStringLiteral("BB"), QStringLiteral("巴巴多斯") },
		{ QStringLiteral("BD"), QStringLiteral("孟加拉国") },
		{ QStringLiteral("BE"), QStringLiteral("比利时") },
		{ QStringLiteral("BF"), QStringLiteral("布基纳法索") },
		{ QStringLiteral("BG"), QStringLiteral("保加利亚") },
		{ QStringLiteral("BH"), QStringLiteral("巴林") },
		{ QStringLiteral("BI"), QStringLiteral("布隆迪") },
		{ QStringLiteral("BJ"), QStringLiteral("贝宁") },
		{ QStringLiteral("BL"), QStringLiteral("圣巴泰勒米") },
		{ QStringLiteral("BM"), QStringLiteral("百慕大") },
		{ QStringLiteral("BN"), QStringLiteral("文莱") },
		{ QStringLiteral("BO"), QStringLiteral("玻利维亚") },
		{ QStringLiteral("BQ"), QStringLiteral("荷属加勒比区") },
		{ QStringLiteral("BR"), QStringLiteral("巴西") },
		{ QStringLiteral("BS"), QStringLiteral("巴哈马") },
		{ QStringLiteral("BT"), QStringLiteral("不丹") },
		{ QStringLiteral("BV"), QStringLiteral("布韦岛") },
		{ QStringLiteral("BW"), QStringLiteral("博茨瓦纳") },
		{ QStringLiteral("BY"), QStringLiteral("白俄罗斯") },
		{ QStringLiteral("BZ"), QStringLiteral("伯利兹") },
		{ QStringLiteral("CA"), QStringLiteral("加拿大") },
		{ QStringLiteral("CC"), QStringLiteral("科科斯（基林）群岛") },
		{ QStringLiteral("CD"), QStringLiteral("刚果（金）") },
		{ QStringLiteral("CF"), QStringLiteral("中非共和国") },
		{ QStringLiteral("CG"), QStringLiteral("刚果（布）") },
		{ QStringLiteral("CH"), QStringLiteral("瑞士") },
		{ QStringLiteral("CI"), QStringLiteral("科特迪瓦") },
		{ QStringLiteral("CK"), QStringLiteral("库克群岛") },
		{ QStringLiteral("CL"), QStringLiteral("智利") },
		{ QStringLiteral("CM"), QStringLiteral("喀麦隆") },
		{ QStringLiteral("CN"), QStringLiteral("中国") },
		{ QStringLiteral("CO"), QStringLiteral("哥伦比亚") },
		{ QStringLiteral("CP"), QStringLiteral("克利珀顿岛") },
		{ QStringLiteral("CR"), QStringLiteral("哥斯达黎加") },
		{ QStringLiteral("CU"), QStringLiteral("古巴") },
		{ QStringLiteral("CV"), QStringLiteral("佛得角") },
		{ QStringLiteral("CW"), QStringLiteral("库拉索") },
		{ QStringLiteral("CX"), QStringLiteral("圣诞岛") },
		{ QStringLiteral("CY"), QStringLiteral("塞浦路斯") },
		{ QStringLiteral("CZ"), QStringLiteral("捷克") },
		{ QStringLiteral("DE"), QStringLiteral("德国") },
		{ QStringLiteral("DG"), QStringLiteral("迪戈加西亚岛") },
		{ QStringLiteral("DJ"), QStringLiteral("吉布提") },
		{ QStringLiteral("DK"), QStringLiteral("丹麦") },
		{ QStringLiteral("DM"), QStringLiteral("多米尼克") },
		{ QStringLiteral("DO"), QStringLiteral("多米尼加共和国") },
		{ QStringLiteral("DZ"), QStringLiteral("阿尔及利亚") },
		{ QStringLiteral("EA"), QStringLiteral("休达及梅利利亚") },
		{ QStringLiteral("EC"), QStringLiteral("厄瓜多尔") },
		{ QStringLiteral("EE"), QStringLiteral("爱沙尼亚") },
		{ QStringLiteral("EG"), QStringLiteral("埃及") },
		{ QStringLiteral("EH"), QStringLiteral("西撒哈拉") },
		{ QStringLiteral("ER"), QStringLiteral("厄立特里亚") },
		{ QStringLiteral("ES"), QStringLiteral("西班牙") },
		{ QStringLiteral("ET"), QStringLiteral("埃塞俄比亚") },
		{ QStringLiteral("EU"), QStringLiteral("欧盟") },
		{ QStringLiteral("EZ"), QStringLiteral("欧元区") },
		{ QStringLiteral("FI"), QStringLiteral("芬兰") },
		{ QStringLiteral("FJ"), QStringLiteral("斐济") },
		{ QStringLiteral("FK"), QStringLiteral("福克兰群岛") },
		{ QStringLiteral("FM"), QStringLiteral("密克罗尼西亚") },
		{ QStringLiteral("FO"), QStringLiteral("法罗群岛") },
		{ QStringLiteral("FR"), QStringLiteral("法国") },
		{ QStringLiteral("GA"), QStringLiteral("加蓬") },
		{ QStringLiteral("GB"), QStringLiteral("英国") },
		{ QStringLiteral("GD"), QStringLiteral("格林纳达") },
		{ QStringLiteral("GE"), QStringLiteral("格鲁吉亚") },
		{ QStringLiteral("GF"), QStringLiteral("法属圭亚那") },
		{ QStringLiteral("GG"), QStringLiteral("根西岛") },
		{ QStringLiteral("GH"), QStringLiteral("加纳") },
		{ QStringLiteral("GI"), QStringLiteral("直布罗陀") },
		{ QStringLiteral("GL"), QStringLiteral("格陵兰") },
		{ QStringLiteral("GM"), QStringLiteral("冈比亚") },
		{ QStringLiteral("GN"), QStringLiteral("几内亚") },
		{ QStringLiteral("GP"), QStringLiteral("瓜德罗普") },
		{ QStringLiteral("GQ"), QStringLiteral("赤道几内亚") },
		{ QStringLiteral("GR"), QStringLiteral("希腊") },
		{ QStringLiteral("GS"), QStringLiteral("南乔治亚和南桑威奇群岛") },
		{ QStringLiteral("GT"), QStringLiteral("危地马拉") },
		{ QStringLiteral("GU"), QStringLiteral("关岛") },
		{ QStringLiteral("GW"), QStringLiteral("几内亚比绍") },
		{ QStringLiteral("GY"), QStringLiteral("圭亚那") },
		{ QStringLiteral("HK"), QStringLiteral("中国香港特别行政区") },
		{ QStringLiteral("HM"), QStringLiteral("赫德岛和麦克唐纳群岛") },
		{ QStringLiteral("HN"), QStringLiteral("洪都拉斯") },
		{ QStringLiteral("HR"), QStringLiteral("克罗地亚") },
		{ QStringLiteral("HT"), QStringLiteral("海地") },
		{ QStringLiteral("HU"), QStringLiteral("匈牙利") },
		{ QStringLiteral("IC"), QStringLiteral("加纳利群岛") },
		{ QStringLiteral("ID"), QStringLiteral("印度尼西亚") },
		{ QStringLiteral("IE"), QStringLiteral("爱尔兰") },
		{ QStringLiteral("IL"), QStringLiteral("以色列") },
		{ QStringLiteral("IM"), QStringLiteral("马恩岛") },
		{ QStringLiteral("IN"), QStringLiteral("印度") },
		{ QStringLiteral("IO"), QStringLiteral("英属印度洋领地") },
		{ QStringLiteral("IQ"), QStringLiteral("伊拉克") },
		{ QStringLiteral("IR"), QStringLiteral("伊朗") },
		{ QStringLiteral("IS"), QStringLiteral("冰岛") },
		{ QStringLiteral("IT"), QStringLiteral("意大利") },
		{ QStringLiteral("JE"), QStringLiteral("泽西岛") },
		{ QStringLiteral("JM"), QStringLiteral("牙买加") },
		{ QStringLiteral("JO"), QStringLiteral("约旦") },
		{ QStringLiteral("JP"), QStringLiteral("日本") },
		{ QStringLiteral("KE"), QStringLiteral("肯尼亚") },
		{ QStringLiteral("KG"), QStringLiteral("吉尔吉斯斯坦") },
		{ QStringLiteral("KH"), QStringLiteral("柬埔寨") },
		{ QStringLiteral("KI"), QStringLiteral("基里巴斯") },
		{ QStringLiteral("KM"), QStringLiteral("科摩罗") },
		{ QStringLiteral("KN"), QStringLiteral("圣基茨和尼维斯") },
		{ QStringLiteral("KP"), QStringLiteral("朝鲜") },
		{ QStringLiteral("KR"), QStringLiteral("韩国") },
		{ QStringLiteral("KW"), QStringLiteral("科威特") },
		{ QStringLiteral("KY"), QStringLiteral("开曼群岛") },
		{ QStringLiteral("KZ"), QStringLiteral("哈萨克斯坦") },
		{ QStringLiteral("LA"), QStringLiteral("老挝") },
		{ QStringLiteral("LB"), QStringLiteral("黎巴嫩") },
		{ QStringLiteral("LC"), QStringLiteral("圣卢西亚") },
		{ QStringLiteral("LI"), QStringLiteral("列支敦士登") },
		{ QStringLiteral("LK"), QStringLiteral("斯里兰卡") },
		{ QStringLiteral("LR"), QStringLiteral("利比里亚") },
		{ QStringLiteral("LS"), QStringLiteral("莱索托") },
		{ QStringLiteral("LT"), QStringLiteral("立陶宛") },
		{ QStringLiteral("LU"), QStringLiteral("卢森堡") },
		{ QStringLiteral("LV"), QStringLiteral("拉脱维亚") },
		{ QStringLiteral("LY"), QStringLiteral("利比亚") },
		{ QStringLiteral("MA"), QStringLiteral("摩洛哥") },
		{ QStringLiteral("MC"), QStringLiteral("摩纳哥") },
		{ QStringLiteral("MD"), QStringLiteral("摩尔多瓦") },
		{ QStringLiteral("ME"), QStringLiteral("黑山") },
		{ QStringLiteral("MF"), QStringLiteral("法属圣马丁") },
		{ QStringLiteral("MG"), QStringLiteral("马达加斯加") },
		{ QStringLiteral("MH"), QStringLiteral("马绍尔群岛") },
		{ QStringLiteral("MK"), QStringLiteral("北马其顿") },
		{ QStringLiteral("ML"), QStringLiteral("马里") },
		{ QStringLiteral("MM"), QStringLiteral("缅甸") },
		{ QStringLiteral("MN"), QStringLiteral("蒙古") },
		{ QStringLiteral("MO"), QStringLiteral("中国澳门特别行政区") },
		{ QStringLiteral("MP"), QStringLiteral("北马里亚纳群岛") },
		{ QStringLiteral("MQ"), QStringLiteral("马提尼克") },
		{ QStringLiteral("MR"), QStringLiteral("毛里塔尼亚") },
		{ QStringLiteral("MS"), QStringLiteral("蒙特塞拉特") },
		{ QStringLiteral("MT"), QStringLiteral("马耳他") },
		{ QStringLiteral("MU"), QStringLiteral("毛里求斯") },
		{ QStringLiteral("MV"), QStringLiteral("马尔代夫") },
		{ QStringLiteral("MW"), QStringLiteral("马拉维") },
		{ QStringLiteral("MX"), QStringLiteral("墨西哥") },
		{ QStringLiteral("MY"), QStringLiteral("马来西亚") },
		{ QStringLiteral("MZ"), QStringLiteral("莫桑比克") },
		{ QStringLiteral("NA"), QStringLiteral("纳米比亚") },
		{ QStringLiteral("NC"), QStringLiteral("新喀里多尼亚") },
		{ QStringLiteral("NE"), QStringLiteral("尼日尔") },
		{ QStringLiteral("NF"), QStringLiteral("诺福克岛") },
		{ QStringLiteral("NG"), QStringLiteral("尼日利亚") },
		{ QStringLiteral("NI"), QStringLiteral("尼加拉瓜") },
		{ QStringLiteral("NL"), QStringLiteral("荷兰") },
		{ QStringLiteral("NO"), QStringLiteral("挪威") },
		{ QStringLiteral("NP"), QStringLiteral("尼泊尔") },
		{ QStringLiteral("NR"), QStringLiteral("瑙鲁") },
		{ QStringLiteral("NU"), QStringLiteral("纽埃") },
		{ QStringLiteral("NZ"), QStringLiteral("新西兰") },
		{ QStringLiteral("OM"), QStringLiteral("阿曼") },
		{ QStringLiteral("PA"), QStringLiteral("巴拿马") },
		{ QStringLiteral("PE"), QStringLiteral("秘鲁") },
		{ QStringLiteral("PF"), QStringLiteral("法属波利尼西亚") },
		{ QStringLiteral("PG"), QStringLiteral("巴布亚新几内亚") },
		{ QStringLiteral("PH"), QStringLiteral("菲律宾") },
		{ QStringLiteral("PK"), QStringLiteral("巴基斯坦") },
		{ QStringLiteral("PL"), QStringLiteral("波兰") },
		{ QStringLiteral("PM"), QStringLiteral("圣皮埃尔和密克隆群岛") },
		{ QStringLiteral("PN"), QStringLiteral("皮特凯恩群岛") },
		{ QStringLiteral("PR"), QStringLiteral("波多黎各") },
		{ QStringLiteral("PS"), QStringLiteral("巴勒斯坦领土") },
		{ QStringLiteral("PT"), QStringLiteral("葡萄牙") },
		{ QStringLiteral("PW"), QStringLiteral("帕劳") },
		{ QStringLiteral("PY"), QStringLiteral("巴拉圭") },
		{ QStringLiteral("QA"), QStringLiteral("卡塔尔") },
		{ QStringLiteral("QO"), QStringLiteral("大洋洲边远群岛") },
		{ QStringLiteral("RE"), QStringLiteral("留尼汪") },
		{ QStringLiteral("RO"), QStringLiteral("罗马尼亚") },
		{ QStringLiteral("RS"), QStringLiteral("塞尔维亚") },
		{ QStringLiteral("RU"), QStringLiteral("俄罗斯") },
		{ QStringLiteral("RW"), QStringLiteral("卢旺达") },
		{ QStringLiteral("SA"), QStringLiteral("沙特阿拉伯") },
		{ QStringLiteral("SB"), QStringLiteral("所罗门群岛") },
		{ QStringLiteral("SC"), QStringLiteral("塞舌尔") },
		{ QStringLiteral("SD"), QStringLiteral("苏丹") },
		{ QStringLiteral("SE"), QStringLiteral("瑞典") },
		{ QStringLiteral("SG"), QStringLiteral("新加坡") },
		{ QStringLiteral("SH"), QStringLiteral("圣赫勒拿") },
		{ QStringLiteral("SI"), QStringLiteral("斯洛文尼亚") },
		{ QStringLiteral("SJ"), QStringLiteral("斯瓦尔巴和扬马延") },
		{ QStringLiteral("SK"), QStringLiteral("斯洛伐克") },
		{ QStringLiteral("SL"), QStringLiteral("塞拉利昂") },
		{ QStringLiteral("SM"), QStringLiteral("圣马力诺") },
		{ QStringLiteral("SN"), QStringLiteral("塞内加尔") },
		{ QStringLiteral("SO"), QStringLiteral("索马里") },
		{ QStringLiteral("SR"), QStringLiteral("苏里南") },
		{ QStringLiteral("SS"), QStringLiteral("南苏丹") },
		{ QStringLiteral("ST"), QStringLiteral("圣多美和普林西比") },
		{ QStringLiteral("SV"), QStringLiteral("萨尔瓦多") },
		{ QStringLiteral("SX"), QStringLiteral("荷属圣马丁") },
		{ QStringLiteral("SY"), QStringLiteral("叙利亚") },
		{ QStringLiteral("SZ"), QStringLiteral("斯威士兰") },
		{ QStringLiteral("TA"), QStringLiteral("特里斯坦-达库尼亚群岛") },
		{ QStringLiteral("TC"), QStringLiteral("特克斯和凯科斯群岛") },
		{ QStringLiteral("TD"), QStringLiteral("乍得") },
		{ QStringLiteral("TF"), QStringLiteral("法属南部领地") },
		{ QStringLiteral("TG"), QStringLiteral("多哥") },
		{ QStringLiteral("TH"), QStringLiteral("泰国") },
		{ QStringLiteral("TJ"), QStringLiteral("塔吉克斯坦") },
		{ QStringLiteral("TK"), QStringLiteral("托克劳") },
		{ QStringLiteral("TL"), QStringLiteral("东帝汶") },
		{ QStringLiteral("TM"), QStringLiteral("土库曼斯坦") },
		{ QStringLiteral("TN"), QStringLiteral("突尼斯") },
		{ QStringLiteral("TO"), QStringLiteral("汤加") },
		{ QStringLiteral("TR"), QStringLiteral("土耳其") },
		{ QStringLiteral("TT"), QStringLiteral("特立尼达和多巴哥") },
		{ QStringLiteral("TV"), QStringLiteral("图瓦卢") },
		{ QStringLiteral("TW"), QStringLiteral("台湾") },
		{ QStringLiteral("TZ"), QStringLiteral("坦桑尼亚") },
		{ QStringLiteral("UA"), QStringLiteral("乌克兰") },
		{ QStringLiteral("UG"), QStringLiteral("乌干达") },
		{ QStringLiteral("UM"), QStringLiteral("美国本土外小岛屿") },
		{ QStringLiteral("UN"), QStringLiteral("联合国") },
		{ QStringLiteral("US"), QStringLiteral("美国") },
		{ QStringLiteral("UY"), QStringLiteral("乌拉圭") },
		{ QStringLiteral("UZ"), QStringLiteral("乌兹别克斯坦") },
		{ QStringLiteral("VA"), QStringLiteral("梵蒂冈") },
		{ QStringLiteral("VC"), QStringLiteral("圣文森特和格林纳丁斯") },
		{ QStringLiteral("VE"), QStringLiteral("委内瑞拉") },
		{ QStringLiteral("VG"), QStringLiteral("英属维尔京群岛") },
		{ QStringLiteral("VI"), QStringLiteral("美属维尔京群岛") },
		{ QStringLiteral("VN"), QStringLiteral("越南") },
		{ QStringLiteral("VU"), QStringLiteral("瓦努阿图") },
		{ QStringLiteral("WF"), QStringLiteral("瓦利斯和富图纳") },
		{ QStringLiteral("WS"), QStringLiteral("萨摩亚") },
		{ QStringLiteral("XA"), QStringLiteral("伪地区") },
		{ QStringLiteral("XB"), QStringLiteral("伪双向语言地区") },
		{ QStringLiteral("XK"), QStringLiteral("科索沃") },
		{ QStringLiteral("YE"), QStringLiteral("也门") },
		{ QStringLiteral("YT"), QStringLiteral("马约特") },
		{ QStringLiteral("ZA"), QStringLiteral("南非") },
		{ QStringLiteral("ZM"), QStringLiteral("赞比亚") },
		{ QStringLiteral("ZW"), QStringLiteral("津巴布韦") },
		{ QStringLiteral("ZZ"), QStringLiteral("未知地区") },
	};
	return map;
}

void LocalizeCountryInfo(Info &info) {
	const auto it = ZhCountryNames().constFind(info.iso2);
	if (it == ZhCountryNames().cend()) return;
	const auto zh = it.value();
	if (info.name != zh) {
		// 原英文名合并进 alternativeName，保证中文/英文都能搜索到
		auto alt = info.alternativeName;
		if (!info.name.isEmpty() && alt.indexOf(info.name, 0, Qt::CaseInsensitive) < 0) {
			alt = alt.isEmpty() ? info.name : (alt + ' ' + info.name);
		}
		info.alternativeName = alt;
		info.name = zh;
	}
}

QString LocalizeCountryName(const QString &iso, const QString &fallback) {
	const auto it = ZhCountryNames().constFind(iso);
	return (it != ZhCountryNames().cend()) ? it.value() : fallback;
}

} // namespace

CountriesInstance::CountriesInstance() {
}

const std::vector<Info> &CountriesInstance::list() const {
	if (_list.empty()) {
		_list = (FallbackList | ranges::to_vector);
		for (auto &entry : _list) LocalizeCountryInfo(entry);
	}
	return _list;
}

void CountriesInstance::setList(std::vector<Info> &&infos) {
	_list = std::move(infos);
	for (auto &entry : _list) LocalizeCountryInfo(entry);
	_byCode.clear();
	_byISO2.clear();
	_updated.fire({});
}

const CountriesInstance::Map &CountriesInstance::byCode() const {
	if (_byCode.empty()) {
		_byCode.reserve(list().size());
		for (const auto &entry : list()) {
			for (const auto &code : entry.codes) {
				_byCode.insert(code.callingCode, &entry);
			}
		}
	}
	return _byCode;
}

const CountriesInstance::Map &CountriesInstance::byISO2() const {
	if (_byISO2.empty()) {
		_byISO2.reserve(list().size());
		for (const auto &entry : list()) {
			_byISO2.insert(entry.iso2, &entry);
		}
	}
	return _byISO2;
}

QString CountriesInstance::validPhoneCode(QString fullCode) const {
	const auto &listByCode = byCode();
	while (fullCode.length()) {
		const auto i = listByCode.constFind(fullCode);
		if (i != listByCode.cend()) {
			return fullCode;
		}
		fullCode.chop(1);
	}
	return QString();
}

QString CountriesInstance::countryNameByISO2(
		const QString &iso,
		Naming naming) const {
	if (naming == Naming::Polls
		&& !iso.compare(u"FT"_q, Qt::CaseInsensitive)) {
		return u"Fragment"_q;
	}
	const auto &listByISO2 = byISO2();
	const auto i = listByISO2.constFind(iso);
	return (i != listByISO2.cend()) ? LocalizeCountryName(iso, (*i)->name) : QString();
}

QString CountriesInstance::countryISO2ByPhone(const QString &phone) const {
	const auto &listByCode = byCode();
	const auto code = validPhoneCode(phone);
	const auto i = listByCode.find(code);
	return (i != listByCode.cend()) ? (*i)->iso2 : QString();
}

QString CountriesInstance::flagEmojiByISO2(const QString &iso) const {
	if (iso.size() != 2
		|| iso.front() < 'A'
		|| iso.front() > 'Z'
		|| iso.back() < 'A'
		|| iso.back() > 'Z') {
		return QString();
	} else if (iso == u"FT"_q) {
		return QString::fromUtf8(
			"\xF0\x9F\x8F\xB4\xE2\x80\x8D\xE2\x98\xA0\xEF\xB8\x8F");
	}
	auto result = QString(4, QChar(0xD83C));
	result[1] = QChar(iso.front().unicode() - 'A' + 0xDDE6);
	result[3] = QChar(iso.back().unicode() - 'A' + 0xDDE6);
	return result;
}

FormatResult CountriesInstance::format(FormatArgs args) const {
	// Ported from TDLib.
	if (args.phone.isEmpty()) {
		return FormatResult();
	}
	const auto &phoneNumber = args.phone;

	auto bestCountryPtr = (const Info*)nullptr;
	auto bestCallingCodePtr = (const CallingCodeInfo*)nullptr;
	auto bestLength = size_t(0);
	[[maybe_unused]] auto isPrefix = false;
	for (const auto &country : list()) {
		for (auto &callingCode : country.codes) {
			if (phoneNumber.startsWith(callingCode.callingCode)) {
				const auto codeSize = callingCode.callingCode.size();
				for (const auto &prefix : callingCode.prefixes) {
					if (prefix.startsWith(base::StringViewMid(phoneNumber, codeSize))) {
						isPrefix = true;
					}
					if ((codeSize + prefix.size()) > bestLength &&
							base::StringViewMid(phoneNumber, codeSize).startsWith(prefix)) {
						bestCountryPtr = &country;
						bestCallingCodePtr = &callingCode;
						bestLength = codeSize + prefix.size();
					}
				}
			}
			if (callingCode.callingCode.startsWith(phoneNumber)) {
				isPrefix = true;
			}
		}
	}
	if (bestCountryPtr == nullptr) {
		return FormatResult{ .formatted = phoneNumber };
	}
	if (args.onlyCode) {
		return FormatResult{ .code = bestCallingCodePtr->callingCode };
	}

	const auto codeSize = int(bestCallingCodePtr->callingCode.size());

	if (args.onlyGroups && args.incomplete) {
		auto initialGroups = args.skipCode
			? QVector<int>()
			: QVector<int>{ codeSize };
		auto initialGroupsSize = 0;
		if (bestCallingCodePtr->patterns.empty()) {
			return FormatResult{ .groups = std::move(initialGroups) };
		}
		auto bestGroups = initialGroups;
		auto bestGroupsSize = initialGroupsSize;
		auto bestPatternMaxMatches = -1;
		for (const auto &pattern : bestCallingCodePtr->patterns) {
			auto groups = initialGroups;
			auto groupSize = initialGroupsSize;
			auto lastSpacesCount = 0;
			auto maxMatchedDigits = 0;
			auto isNotBestPattern = false;
			for (auto i = 0; i < pattern.size(); i++) {
				const auto c = pattern.at(i);
				if (c.isDigit()) {
					const auto n = (i - lastSpacesCount) + codeSize;
					if (n < phoneNumber.size()) {
						if (phoneNumber.at(n) == c) {
							maxMatchedDigits++;
						} else {
							isNotBestPattern = true;
						}
					} else {
						isNotBestPattern = true;
					}
				}
				if (c.isSpace()) {
					groups.push_back(base::take(groupSize));
					lastSpacesCount++;
				} else {
					groupSize++;
				}
			}
			if (maxMatchedDigits > bestPatternMaxMatches) {
				bestPatternMaxMatches = isNotBestPattern
					? -1
					: maxMatchedDigits;
				bestGroups = std::move(groups);
				bestGroupsSize = groupSize;
			}
		}
		if (bestGroupsSize) {
			bestGroups.push_back(base::take(bestGroupsSize));
		}
		return FormatResult{ .groups = std::move(bestGroups) };
	}

	const auto formattedPart = phoneNumber.mid(codeSize);
	auto formattedResult = formattedPart;
	auto groups = QVector<int>();
	auto maxMatchedDigits = size_t(0);
	for (auto &pattern : bestCallingCodePtr->patterns) {
		auto resultGroups = QVector<int>();
		auto result = QString();
		auto currentPatternPos = int(0);
		auto isFailedMatch = false;
		auto matchedDigits = size_t(0);
		auto groupSize = 0;
		for (const auto &c : formattedPart) {
			while ((currentPatternPos < pattern.size())
				&& (pattern[currentPatternPos] != 'X')
				&& !pattern[currentPatternPos].isDigit()) {
				if (args.onlyGroups) {
					resultGroups.push_back(groupSize);
					groupSize = 0;
				} else {
					result += pattern[currentPatternPos];
				}
				currentPatternPos++;
			}
			// Don't add an extra space to the end.
			// if (!args.onlyGroups && (currentPatternPos == pattern.size())) {
			// 	result += ' ';
			// }
			if ((currentPatternPos >= pattern.size())
				|| (pattern[currentPatternPos] == 'X')) {
				currentPatternPos++;
				if (args.onlyGroups) {
					groupSize++;
				} else {
					result += c;
				}
			} else {
				if (c == pattern[currentPatternPos]) {
					matchedDigits++;
					currentPatternPos++;
					if (args.onlyGroups) {
						groupSize++;
					} else {
						result += c;
					}
				} else {
					isFailedMatch = true;
					break;
				}
			}
		}
		if (groupSize) {
			resultGroups.push_back(groupSize);
		}
		if (!isFailedMatch && matchedDigits >= maxMatchedDigits) {
			maxMatchedDigits = matchedDigits;
			if (args.onlyGroups) {
				groups = std::move(resultGroups);
			} else {
				formattedResult = std::move(result);
			}
		}
	}

	if (!args.skipCode) {
		if (args.onlyGroups) {
			groups.push_front(codeSize);
		} else {
			formattedResult = '+'
				+ bestCallingCodePtr->callingCode
				+ ' '
				+ std::move(formattedResult);
		}
	}

	return FormatResult{
		.formatted = (args.onlyGroups
			? QString()
			: std::move(formattedResult)),
		.groups = std::move(groups),
	};
}

rpl::producer<> CountriesInstance::updated() const {
	return _updated.events();
}

CountriesInstance &Instance() {
	return SingleInstance;
}

QString ExtractPhoneCode(const QString &phone) {
	return Instance().format({ .phone = phone, .onlyCode = true }).code;
}

QVector<int> Groups(const QString &phone) {
	return Instance().format({
		.phone = phone,
		.onlyGroups = true,
		.incomplete = true,
	}).groups;
}

} // namespace Countries
