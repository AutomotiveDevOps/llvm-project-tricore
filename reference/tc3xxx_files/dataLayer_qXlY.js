/**
 * 
 * FileName: datalayer.js
 * Description: This script is used to perform the data layer operation when the application notes of documentation is scrolled 30% or clicked on the download pdf button on the application note.
 * Author: Suhas Meti
 * 
 * */


// Function to get the value of the 'OptanonConsent' cookie
function getOptanonConsentCookieValue() {
  // Split the document.cookie string by ';' to get individual cookies
  const cookiesArray = document.cookie.split(';');

  // Search for the 'OptanonConsent' cookie and retrieve its value
  for (let cookie of cookiesArray) {
    if (cookie.startsWith(' OptanonConsent=')) {
      const consentValue = cookie.split('=');
      return consentValue;
    }
  }
  return null;  // Return null if the 'OptanonConsent' cookie is not found
}

function extractValueAfterConsentId(array) {
  const index = array.indexOf('&consentId');
  if (index !== -1 && index < array.length - 1) {
    return array[index + 1];
  }
  return null;
}


// Usage
const optanonConsentValue = getOptanonConsentCookieValue();

const valueAfterConsentId = extractValueAfterConsentId(optanonConsentValue);

function removeInteractionCount(paramString) {
  const parts = paramString.split('&interactionCount');
  return parts[0];
}

const resultString = removeInteractionCount(valueAfterConsentId);

let scrollPercentRounded;

window.addEventListener("scroll", () => {
  var scrollTop = $(window).scrollTop();
  var docHeight = $(document).height();
  var winHeight = $(window).height();
  var scrollPercent = (scrollTop) / (docHeight - winHeight);
  scrollPercentRounded = Math.round(scrollPercent * 100);

  if (scrollPercentRounded >= 30) {

    var anchorElem = document.getElementById('ifx-applicationNote-page-metadata');

    if (anchorElem === null || anchorElem === undefined) {
      return;
    }

    const dataDownloadURL = anchorElem.getAttribute('data-downloadUrl');
    const dataLanguage = anchorElem.getAttribute('data-language');
    const dataAccessmode = anchorElem.getAttribute('data-accessmode');
    const dataConfidentialityLevel = anchorElem.getAttribute('data-confidentialityLevel');
    const dataDivision = anchorElem.getAttribute('data-division');
    const dataProductLine = anchorElem.getAttribute('data-productLine');
    const dataDocumentationGroup = anchorElem.getAttribute('data-documentationGroup');
    const dataChronicleId = anchorElem.getAttribute('data-chronicleId');
    const dataDisplayTitle = anchorElem.getAttribute('data-displayTitle');

    const url = new URL(dataDownloadURL);
    const params = new URLSearchParams(url.search);
    const fileId = params.get('fileId');

    //call the add pageName to storage function
    addPageNameToStorage("gx.download","download","Scroll", dataChronicleId, dataAccessmode, dataDocumentationGroup, dataConfidentialityLevel, dataDisplayTitle, dataDivision, dataDownloadURL, fileId, dataLanguage, dataProductLine, resultString);

  }


});

function dataLayerPush(parameter1, language, accessmode, confidentialityLevel, division, productLine, documentationGroup, chronicleId, downloadUrl, displayTitle) {


  if (parameter1 === "PDF Download") {
    var eventCategory = 'PDF Download';
    var eventAction = 'Clicked';
    var eventLabel = 'File Name';

    const url = new URL(downloadUrl);
    const params = new URLSearchParams(url.search);
    const fileId = params.get('fileId');

    //call the add pageName to storage function
    const resultStringVID = removeInteractionCount(valueAfterConsentId);

    addPageNameToStorage('gx.download',"download","Download", chronicleId, accessmode, documentationGroup, confidentialityLevel, displayTitle, division, downloadUrl, fileId, language, productLine, resultStringVID);

  } else {
    console.log('invalid operation');
  }
}

function addPageNameToStorage(eventInfo, eventName, eventSourceLabel, chronicleId, accessmode, documentationGroup, confidentialityLevel, displayTitle, division, downloadUrl, fileId, language, productLine, resultStringVID) {
  var jsonObject = {
    'event': eventInfo,
    'eventName': eventName,
    'eventOrigin': 'source_code',
    'download': {
      'eventLabel': '',
      'eventSource': 'documentation.infineon.com',
      'eventSourceLabel': eventSourceLabel,
      'fileCategory': documentationGroup,
      'fileDisplayTitle': displayTitle,
      'fileId': fileId,
      'fileAccessMode': accessmode,
      'fileConfidentialityLevel': confidentialityLevel,
      'fileDownloadUrl': downloadUrl,
      'fileProductLine': productLine,
      'fileDivision': division,
      'fileDivisionID': '',
      'filePrimaryISPN': '',
      'fileLanguage': language,
      'isGated': false,
      'VID': resultStringVID
    }
  };


  // Get the current URL
  const currentURL = window.location.href;

  // Create a new URL object
  const urlFileName = new URL(currentURL);

  // Extract the pathname from the URL
  const pathname = urlFileName.pathname;

  // Split the pathname by '/' and get the last segment
  const segments = pathname.split('/');
  const fileName = segments[segments.length - 1];
  // Retrieve the array from session storage or initialize as an empty array if it does not exist
  let storedPageNames = JSON.parse(sessionStorage.getItem('pageNames')) || [];

  // Check if the page name already exists in the array
  if (!storedPageNames.includes(fileName)) {
    // Add the page name to the array
    storedPageNames.push(fileName);

    // Update the array in the session storage
    sessionStorage.setItem('pageNames', JSON.stringify(storedPageNames));

    // Push the data to the data layer
    dataLayer.push(jsonObject);

  } else {
    console.log('Page name already exists:', fileName);
  }
}
